#include "cards.h"
#include "sqlite3.h"
#include <charconv>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <unordered_map>
#include <vector>


struct database_closer {
    void operator()(sqlite3* db) const { sqlite3_close(db); }
};

struct statement_finalizer {
    void operator()(sqlite3_stmt* statement) const { sqlite3_finalize(statement); }
};

using database_handle  = std::unique_ptr<sqlite3, database_closer>;
using statement_handle = std::unique_ptr<sqlite3_stmt, statement_finalizer>;



// helpers
static database_handle open_database(const std::string& path) {
    sqlite3* raw = nullptr;
    const int status = sqlite3_open_v2(path.c_str(), &raw, SQLITE_OPEN_READONLY, nullptr);
    database_handle db(raw); // closes even if opening failed

    if (status != SQLITE_OK) {
        const std::string reason = raw ? sqlite3_errmsg(raw) : "out of memory";
        throw std::runtime_error("Could not open " + path + ": " + reason);
    }
    return db;
}

static void check(sqlite3* db, int status) {
    if (status != SQLITE_OK) {
        throw std::runtime_error(sqlite3_errmsg(db));
    }
}

static statement_handle prepare(sqlite3* db, const std::string& sql) {
    sqlite3_stmt* raw = nullptr;
    check(db, sqlite3_prepare_v2(db, sql.c_str(), -1, &raw, nullptr));
    return statement_handle(raw);
}

// Moves to the next row. true = got a row, false = no more rows.
static bool next_row(sqlite3* db, sqlite3_stmt* statement) {
    const int status = sqlite3_step(statement);
    if (status == SQLITE_ROW)  return true;
    if (status == SQLITE_DONE) return false;
    throw std::runtime_error(sqlite3_errmsg(db));
}

// NULL text becomes "" instead of crashing.
static std::string column_string(sqlite3_stmt* statement, int column) {
    const unsigned char* text = sqlite3_column_text(statement, column);
    return text ? reinterpret_cast<const char*>(text) : "";
}

static std::optional<int> column_optional_int(sqlite3_stmt* statement, int column) {
    if (sqlite3_column_type(statement, column) == SQLITE_NULL) {
        return std::nullopt;
    }
    return sqlite3_column_int(statement, column);
}


static card_type parse_card_type(std::string_view text) {
    if (text == "Creature")    return card_type::creature;
    if (text == "Instant")     return card_type::instant;
    if (text == "Sorcery")     return card_type::sorcery;
    if (text == "Land")        return card_type::land;
    if (text == "Artifact")    return card_type::artifact;
    if (text == "Enchantment") return card_type::enchantment;

    throw std::runtime_error("Unknown card type: " + std::string(text));
}

// Parses text like "{2}{G}{G}". An empty string is a cost of 0.
// Also used for what a land produces, e.g. "{G}".
static mana_cost parse_mana_cost(std::string_view text) {
    mana_cost cost;

    for (std::size_t pos = 0; pos < text.size();) {
        const auto end = text.find('}', pos);
        if (text[pos] != '{' || end == std::string_view::npos || end == pos + 1) {
            throw std::runtime_error("Invalid mana cost: " + std::string(text));
        }

        const auto symbol = text.substr(pos + 1, end - pos - 1);
        pos = end + 1;

        int amount = 1;
        int* component = &cost.generic_cost;
        if (symbol == "W") {
            component = &cost.w_cost;
        } else if (symbol == "U") {
            component = &cost.u_cost;
        } else if (symbol == "B") {
            component = &cost.b_cost;
        } else if (symbol == "R") {
            component = &cost.r_cost;
        } else if (symbol == "G") {
            component = &cost.g_cost;
        } else if (symbol == "C") {
            component = &cost.colorless_cost;
        } else {
            const auto* last = symbol.data() + symbol.size();
            const auto parsed = std::from_chars(symbol.data(), last, amount);
            if (parsed.ec != std::errc{} || parsed.ptr != last || symbol.front() == '-') {
                throw std::runtime_error("Unsupported mana symbol: " + std::string(symbol));
            }
        }

        if (amount > std::numeric_limits<int>::max() - cost.mana_value()) {
            throw std::runtime_error("Mana cost is too large: " + std::string(text));
        }
        *component += amount;
    }

    return cost;
}

static const std::string card_select =
    "SELECT id, name, mana_cost, rules_text, power, toughness, produces "
    "FROM cards";

static card read_card_row(sqlite3_stmt* statement) {
    card result;
    result.id         = sqlite3_column_int(statement, 0);
    result.card_name  = column_string(statement, 1);
    result.rules_text = column_string(statement, 3);
    result.power      = column_optional_int(statement, 4);
    result.toughness  = column_optional_int(statement, 5);

    try {
        result.cost     = parse_mana_cost(column_string(statement, 2));
        result.produces = parse_mana_cost(column_string(statement, 6));
    } catch (const std::exception& error) {
        throw std::runtime_error(result.card_name + ": " + error.what());
    }
    return result;
}

static void add_type(card& target, const std::string& type_text) {
    try {
        target.types.push_back(parse_card_type(type_text));
    } catch (const std::exception& error) {
        throw std::runtime_error(target.card_name + ": " + error.what());
    }
}

// Rules every card must follow, checked once it is fully loaded.
static void validate_card(const card& c) {
    if (c.types.empty()) {
        throw std::runtime_error(c.card_name + ": has no types in card_types");
    }
    if (c.has_type(card_type::creature) && (!c.power || !c.toughness)) {
        throw std::runtime_error(c.card_name + ": creature is missing power or toughness");
    }
}

// ---------------------------------------------------------------------------
// Public functions (declared in cards.h).
// ---------------------------------------------------------------------------
card load_card(const std::string& database_path,
               const std::string& card_name) {
    database_handle db = open_database(database_path);

    // 1. Find the card's row by name.
    statement_handle card_query = prepare(db.get(), card_select + " WHERE name = ?;");
    check(db.get(), sqlite3_bind_text(card_query.get(), 1, card_name.c_str(),
                                      -1, SQLITE_TRANSIENT));

    if (!next_row(db.get(), card_query.get())) {
        throw std::runtime_error("Card not found: " + card_name);
    }
    card result = read_card_row(card_query.get());

    // 2. Add every type listed for its id.
    statement_handle type_query = prepare(db.get(),
        "SELECT type FROM card_types WHERE card_id = ?;");
    check(db.get(), sqlite3_bind_int(type_query.get(), 1, result.id));

    while (next_row(db.get(), type_query.get())) {
        add_type(result, column_string(type_query.get(), 0));
    }

    validate_card(result);
    return result;
    // db, card_query and type_query are cleaned up automatically here.
}

std::vector<card> load_all_cards(const std::string& database_path) {
    database_handle db = open_database(database_path);

    std::vector<card> cards;
    std::unordered_map<int, std::size_t> index_by_id; // card id -> position in cards

    // 1. Every card row.
    statement_handle card_query = prepare(db.get(), card_select + " ORDER BY id;");
    while (next_row(db.get(), card_query.get())) {
        card c = read_card_row(card_query.get());
        index_by_id[c.id] = cards.size();
        cards.push_back(c);
    }

    // 2. Every type row, attached to its card.
    statement_handle type_query = prepare(db.get(),
        "SELECT card_id, type FROM card_types;");
    while (next_row(db.get(), type_query.get())) {
        const int card_id = sqlite3_column_int(type_query.get(), 0);

        const auto found = index_by_id.find(card_id);
        if (found == index_by_id.end()) {
            throw std::runtime_error("card_types lists card_id " + std::to_string(card_id)
                                     + ", but no card has that id");
        }
        add_type(cards[found->second], column_string(type_query.get(), 1));
    }

    for (const card& c : cards) {
        validate_card(c);
    }
    return cards;
}


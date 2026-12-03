#include "cards.h"
#include "sqlite3.h"
#include <charconv>
#include <limits>
#include <stdexcept>
#include <string_view>
#include <vector>

static card_type parse_card_type(std::string_view text) {
    if (text == "Creature")    return card_type::creature;
    if (text == "Instant")     return card_type::instant;
    if (text == "Sorcery")     return card_type::sorcery;
    if (text == "Land")        return card_type::land;
    if (text == "Artifact")    return card_type::artifact;
    if (text == "Enchantment") return card_type::enchantment;

    throw std::runtime_error("Unknown card type: " + std::string(text));
}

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

card load_card(const std::string& database_path,
               const std::string& card_name) {
    card result;

    // 1. Open the database.
    sqlite3* db = nullptr;
    int status = sqlite3_open(database_path.c_str(), &db);

    if (status != SQLITE_OK) {
        std::string message = db
            ? sqlite3_errmsg(db)
            : "Could not allocate a database connection";

        sqlite3_close(db);
        throw std::runtime_error(message);
    }

    // 2. Prepare the query.
    const char* sql =
        "SELECT id, name, mana_cost, rules_text, power, toughness "
        "FROM cards "
        "WHERE name = ?;";

    sqlite3_stmt* statement = nullptr;

    status = sqlite3_prepare_v2(db, sql, -1, &statement, nullptr);

    if (status != SQLITE_OK) {
        std::string message = sqlite3_errmsg(db);
        sqlite3_close(db);
        throw std::runtime_error(message);
    }

    // 3. Fill the first ? placeholder with card_name.
    status = sqlite3_bind_text(
        statement, 1, card_name.c_str(), -1, SQLITE_TRANSIENT
    );

    if (status != SQLITE_OK) {
        std::string message = sqlite3_errmsg(db);
        sqlite3_finalize(statement);
        sqlite3_close(db);
        throw std::runtime_error(message);
    }

    // 4. Execute the query and look for a row.
    status = sqlite3_step(statement);

    if (status != SQLITE_ROW) {
        std::string message = status == SQLITE_DONE
            ? "Card not found: " + card_name
            : sqlite3_errmsg(db);

        sqlite3_finalize(statement);
        sqlite3_close(db);
        throw std::runtime_error(message);
    }

    // 5. Copy the row's values into our struct.
    result.id = sqlite3_column_int(statement, 0);

    result.card_name = reinterpret_cast<const char*>(
        sqlite3_column_text(statement, 1)
    );

    const std::string mana_text = reinterpret_cast<const char*>(
        sqlite3_column_text(statement, 2)
    );

    result.rules_text = reinterpret_cast<const char*>(
        sqlite3_column_text(statement, 3)
    );

    if (sqlite3_column_type(statement, 4) != SQLITE_NULL) {
        result.power = sqlite3_column_int(statement, 4);
    }

    if (sqlite3_column_type(statement, 5) != SQLITE_NULL) {
        result.toughness = sqlite3_column_int(statement, 5);
    }

    // 6. Done with the first query. Reuse the statement variable.
    sqlite3_finalize(statement);
    statement = nullptr;

    // 7. Look up every type for this card's id.
    const char* types_sql =
        "SELECT type FROM card_types WHERE card_id = ?;";

    status = sqlite3_prepare_v2(db, types_sql, -1, &statement, nullptr);
    if (status == SQLITE_OK) {
        status = sqlite3_bind_int(statement, 1, result.id);
    }
    if (status != SQLITE_OK) {
        std::string message = sqlite3_errmsg(db);
        sqlite3_finalize(statement);
        sqlite3_close(db);
        throw std::runtime_error(message);
    }

    // 8. Step through the rows: one row per type.
    std::vector<std::string> type_texts;

    while ((status = sqlite3_step(statement)) == SQLITE_ROW) {
        type_texts.push_back(reinterpret_cast<const char*>(
            sqlite3_column_text(statement, 0)
        ));
    }

    if (status != SQLITE_DONE) {
        std::string message = sqlite3_errmsg(db);
        sqlite3_finalize(statement);
        sqlite3_close(db);
        throw std::runtime_error(message);
    }

    // 9. Release the query and close the connection.
    sqlite3_finalize(statement);
    sqlite3_close(db);

    // 10. Convert the text into C++ values.
    result.cost = parse_mana_cost(mana_text);

    for (const std::string& text : type_texts) {
        result.types.push_back(parse_card_type(text));
    }

    if (result.types.empty()) {
        throw std::runtime_error("Card has no types: " + card_name);
    }

    return result;
}



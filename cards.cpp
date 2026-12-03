#include "cards.h"
#include "sqlite3.h"
#include <charconv>
#include <limits>
#include <stdexcept>
#include <string_view>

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

    // 6. Release the query, close the connection, return the card.
    sqlite3_finalize(statement);
    sqlite3_close(db);

    result.cost = parse_mana_cost(mana_text);
    return result;
}

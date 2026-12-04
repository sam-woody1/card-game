#pragma once

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

struct mana_cost {
    
    int generic_cost = 0; // anytype 

    int w_cost = 0;
    int u_cost = 0;
    int b_cost = 0;
    int r_cost = 0;
    int g_cost = 0;

    int colorless_cost = 0; //colorless mana only
    
    int mana_value () const {
        return generic_cost + w_cost + u_cost + b_cost + r_cost
            + g_cost + colorless_cost; 
    };

};

enum class card_type {
    creature,
    instant,
    sorcery,
    land,
    artifact,
    enchantment
};

struct card{
    int id = 0;

    mana_cost cost;
    std::string card_name;
    std::string rules_text;
    std::vector<card_type> types; // one or more types
    mana_cost produces;           // mana made when tapped (lands); all zero if none

    std::optional<int> power;
    std::optional<int> toughness;

    bool has_type(card_type t) const {
        return std::find(types.begin(), types.end(), t) != types.end();
    }
};

// Load one card by its exact name. Throws std::runtime_error if the
// database can't be opened, the card isn't found, or its data is invalid.
card load_card(const std::string& database_path,
               const std::string& card_name);

// Load every card in the database, ordered by id, using one connection.
std::vector<card> load_all_cards(const std::string& database_path);


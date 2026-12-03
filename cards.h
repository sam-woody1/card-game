#pragma once

#include <string>
#include <optional> 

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

struct card{ 
    int id = 0; 

    mana_cost cost; 
    std::string card_name;
    std::string rules_text; 

    std::optional<int> power;
    std::optional<int> toughness;

};

card load_card(const std::string& database_path,
               const std::string& card_name);


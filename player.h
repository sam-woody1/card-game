#pragma once

#include "cards.h"
#include <string>
#include <vector>

struct mana_pool {
    int white = 0;
    int blue = 0;
    int black = 0;
    int red = 0;
    int green = 0;
    int colorless = 0;
};

struct permanent{
    card source;              // the card this permanent is
    int damage_marked = 0;
    bool tapped = false;
    bool summoning_sick = true;
};

struct Player {
    std::string name;

    int life = 20;

    mana_pool mana;

    std::vector<card> library;
    std::vector<card> hand;
    std::vector<permanent> battlefield;
    std::vector<card> graveyard;
};

void lose_life (Player& player, int amount);
bool Draw_card (Player& player);

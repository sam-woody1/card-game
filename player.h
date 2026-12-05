#pragma once

#include "cards.h"
#include <string>
#include <vector>
#include "mana.h"


struct permanent{
    card source;              // the card this permanent is
    int id = 0;               // unique for the whole game; 0 = not assigned (see enter_battlefield)
    int damage_marked = 0;
    bool tapped = false;
    bool summoning_sick = true;
    bool destroyed = false;
    bool attacking = false;
    int blocking_id = -1;      // id of the attacker this creature blocks, -1 = not blocking
};

struct Player {
    std::string name;

    int life = 20;
    bool drew_from_empty = false;

    mana_pool mana;
    int lands_played_this_turn = 0;

    std::vector<card> library;
    std::vector<card> hand;
    std::vector<permanent> battlefield;
    std::vector<card> graveyard;
};

void lose_life (Player& player, int amount);
bool Draw_card (Player& player);
void gain_life(Player& player, int amount);
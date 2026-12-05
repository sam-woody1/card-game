#pragma once
#include "battle.h"
#include <vector>

struct block {
    int blocker_index; 
    int attacker_id;
};

bool declare_attackers (Battle& b, const std::vector<int>& attacker_indexes);
bool declare_blockers(Battle& b, const std::vector<block>& blocks);

void combat_damage_step(Battle& b);
void end_combat_step(Battle& b);




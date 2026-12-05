#include "combat.h"

bool declare_attackers (Battle& b, const std::vector<int>& attacker_indexes);
bool declare_blockers(Battle& b, const std::vector<block>& blocks);

void combat_damage_step(Battle& b);
void end_combat_step(Battle& b);
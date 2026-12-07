#pragma once
#include "battle.h"


std::vector<target_kind> targets_needed(const card& c);   // one entry per target the player must choose, in order
bool is_valid_target(const Battle& b, target_kind kind, const target& t);
bool targets_are_valid(const Battle& b, const card& c, const std::vector<target>& targets);
void resolve_effect(Battle& b, int controller, const effect& e, const target& t);
void resolve_effects(Battle& b, int controller, const card& c,
                     effect_event event, const std::vector<target>& targets);

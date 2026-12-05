#pragma once
#include "battle.h"


bool needs_target(const card& c);
bool is_valid_target(const Battle& b, target_kind kind, const target& t);
bool targets_are_valid(const Battle& b, const card& c, const target& t);
void resolve_effect(Battle& b, int controller, const effect& e, const target& t);
void resolve_effects(Battle& b, int controller, const card& c,
                     effect_event event, const target& t);

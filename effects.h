
bool needs_target(const card& c);
bool is_valid_target(const Battle&b, target_kind kind, const target& t);
void resolve_effect(Battle& b, int controller, const effect& e, const target& t)
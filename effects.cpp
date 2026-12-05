#include "effects.h"
#include <vector>

// Target kinds the player picks themselves; the rest are worked out automatically.
static bool is_chosen(target_kind kind) {
    return kind == target_kind::any || kind == target_kind::creature ||
           kind == target_kind::player;
}

static bool is_creature_at(const Battle& b, int player_index, int permanent_index) {
    const Player& p = b.players[player_index];
    return permanent_index >= 0 &&
           static_cast<std::size_t>(permanent_index) < p.battlefield.size() &&
           p.battlefield[permanent_index].source.has_type(card_type::creature);
}

bool needs_target(const card& c) {
    for (const effect& e : c.effects) {
        if (e.event == effect_event::cast && is_chosen(e.target)) return true;
    }
    return false;
}

bool is_valid_target(const Battle& b, target_kind kind, const target& t) {
    if (t.player_index < 0 || t.player_index > 1) return false;
    const bool is_player = t.permanent_index == -1;

    switch (kind) {
        case target_kind::any:
            return is_player || is_creature_at(b, t.player_index, t.permanent_index);
        case target_kind::creature:
            return !is_player && is_creature_at(b, t.player_index, t.permanent_index);
        case target_kind::player:
            return is_player;
        default:
            return false;   // the other kinds are never chosen by the player
    }
}

bool targets_are_valid(const Battle& b, const card& c, const target& t) {
    for (const effect& e : c.effects) {
        if (e.event == effect_event::cast && is_chosen(e.target) &&
            !is_valid_target(b, e.target, t)) {
            return false;
        }
    }
    return true;
}

// Everything an effect with this target kind affects.
static std::vector<target> affected(const Battle& b, int controller,
                                    target_kind kind, const target& chosen) {
    std::vector<target> result;
    switch (kind) {
        case target_kind::any:
        case target_kind::creature:
        case target_kind::player:
            // re-check: an earlier effect may have killed it (then this one does nothing)
            if (is_valid_target(b, kind, chosen)) result.push_back(chosen);
            break;
        case target_kind::you:
            result.push_back(target{controller, -1});
            break;
        case target_kind::opponent:
        case target_kind::each_opponent:          // same thing with two players
            result.push_back(target{1 - controller, -1});
            break;
        case target_kind::each_creature:
            for (int p = 0; p < 2; ++p) {
                const auto& field = b.players[p].battlefield;
                for (std::size_t i = 0; i < field.size(); ++i) {
                    if (field[i].source.has_type(card_type::creature)) {
                        result.push_back(target{p, static_cast<int>(i)});
                    }
                }
            }
            break;
        case target_kind::none:
            break;
    }
    return result;
}

// Damage without the state-based check, so several targets can be hit
// before anything dies (dying removes creatures and shifts the indexes).
static void mark_damage(Battle& b, const target& t, int amount) {
    Player& p = b.players[t.player_index];
    if (t.permanent_index == -1) lose_life(p, amount);
    else p.battlefield[t.permanent_index].damage_marked += amount;
}

void resolve_effect(Battle& b, int controller, const effect& e, const target& t) {
    const std::vector<target> targets = affected(b, controller, e.target, t);

    switch (e.action) {
        case effect_action::damage:
            for (const target& each : targets) mark_damage(b, each, e.amount);
            break;
        case effect_action::gain_life:
            for(const target& each : targets)
                if(each.permanent_index == -1)
                    gain_life(b.players[each.player_index], e.amount);
            break;
        case effect_action::draw:
            for(const target& each : targets){
                if (each.permanent_index != -1) continue;
                Player& p = b.players[each.player_index];
                for(int i = 0; i < e.amount; i++)
                    if(!Draw_card(p)) p.drew_from_empty = true;
            }
            break;
        case effect_action::destroy:
            for(const target& each : targets)
                if (each.permanent_index != -1)
                    b.players[each.player_index].battlefield[each.permanent_index].destroyed = true;
            break;
    }
    // No state-based check here: see resolve_effects.
}

void resolve_effects(Battle& b, int controller, const card& c,
                     effect_event event, const target& t) {
    for (const effect& e : c.effects) {
        if (e.event == event) resolve_effect(b, controller, e, t);
    }
    // MTG rule: deaths and 0-life are checked once the WHOLE card has resolved,
    // not between its effects. This also keeps permanent indexes stable while
    // the effects run (a death would shift every creature after it).
    check_state_based_actions(b);
}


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

std::vector<target_kind> targets_needed(const card& c) {
    // A permanent's targets are for its 'enters' effects; a spell's for its 'cast' ones.
    const effect_event when = c.is_permanent() ? effect_event::enters : effect_event::cast;
    std::vector<target_kind> kinds;
    for (const effect& e : c.effects)
        if (e.event == when && is_chosen(e.target))
            kinds.push_back(e.target);
    return kinds;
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

// One target per chosen-target effect, in order; each checked against its own effect's kind.
bool targets_are_valid(const Battle& b, const card& c, const std::vector<target>& targets) {
    const std::vector<target_kind> kinds = targets_needed(c);
    if (targets.size() != kinds.size()) return false;       // too few or too many
    for (std::size_t i = 0; i < kinds.size(); ++i)
        if (!is_valid_target(b, kinds[i], targets[i])) return false;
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
                     effect_event event, const std::vector<target>& targets) {
    std::size_t next = 0;                                   // next unused target
    for (const effect& e : c.effects) {
        if (e.event != event) continue;
        target chosen{};                                    // "no target" for you/opponent/each_creature
        if (is_chosen(e.target) && next < targets.size())
            chosen = targets[next++];
        resolve_effect(b, controller, e, chosen);
    }
    // MTG rule: deaths and 0-life are checked once the WHOLE card has resolved,
    // not between its effects. This also keeps permanent indexes stable while
    // the effects run (a death would shift every creature after it).
    check_state_based_actions(b);
}


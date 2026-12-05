#include "combat.h"

static bool can_attack(const permanent& perm){
    if(!perm.source.has_type(card_type::creature)) return false;
    if(perm.tapped) return false; 
    if(perm.summoning_sick && !perm.source.has_keyword(keyword::haste)) return false;
    return true;
}
bool declare_attackers (Battle& b, const std::vector<int>& attacker_indexes){
    if (b.step != turn_step::declare_attackers) return false;
    Player& p = b.players[b.active_player];

    for(const permanent& perm : p.battlefield)
        if(perm.attacking) return false;

    for(std::size_t i = 0; i < attacker_indexes.size(); i++){
        const int index = attacker_indexes[i];
        if (index < 0 || static_cast<std::size_t>(index)>= p.battlefield.size()) return false;
        if (!can_attack(p.battlefield[index])) return false;
        for (std::size_t j = 0; j < i; ++j)
            if(attacker_indexes[j] ==index) return false; 
    }

    for (const int index : attacker_indexes){
        permanent& perm = p.battlefield[index];
        perm.attacking = true; 
        if(!perm.source.has_keyword(keyword::vigilance)) perm.tapped = true;
    }
    return true;
}
bool declare_blockers(Battle& b, const std::vector<block>& blocks);

void combat_damage_step(Battle& b){
    const int defender = 1 - b.active_player;

    for (const permanent& perm : b.players[b.active_player].battlefield){
        if (!perm.attacking) continue;
        if (perm.blocked) continue;
        mark_damage(b, target{defender, -1}, perm.source.power.value_or(0));
    }

    check_state_based_actions(b);
}
void end_combat_step(Battle& b){
    for (Player& p : b.players)
        for (permanent& perm : p.battlefield){
            perm.attacking = false; 
            perm.blocked = false;
            perm.blocking_id = -1;
        }
}
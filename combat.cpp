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

static bool can_block(const permanent& blocker, const permanent& attacker){
    if(!blocker.source.has_type(card_type::creature)) return false;
    if (blocker.tapped) return false;
    if (attacker.source.has_keyword(keyword::flying) &&
        !blocker.source.has_keyword(keyword::flying)) return false;
    return true;
}
bool declare_blockers(Battle& b, const std::vector<block>& blocks){
    if (b.step != turn_step::declare_blockers) return false;
    Player& defender = b.players[1 - b.active_player];

    for (const permanent& perm : defender.battlefield)
        if (perm.blocking_id != -1) return false; 
    
    for (std::size_t i = 0; i < blocks.size(); ++i) {
        const block& b1 = blocks[i];

        if (b1.blocker_index < 0 || 
            static_cast<std::size_t>(b1.blocker_index) >= defender.battlefield.size()) return false;

        const permanent* attacker = find_permanent(b, b1.attacker_id);
        if(attacker == nullptr || !attacker-> attacking) return false;

        if(!can_block(defender.battlefield[b1.blocker_index], * attacker)) return false;

        for(std::size_t j = 0; j < i; ++j){
            if(blocks[j].blocker_index == b1.blocker_index) return false;
            if(blocks[j].attacker_id == b1.attacker_id) return false;
        }
    }

    for (const block& b1 : blocks){
        defender.battlefield[b1.blocker_index].blocking_id = b1.attacker_id;
        find_permanent(b, b1.attacker_id)->blocked = true;
    }

    return true;
}

static int index_of(const Player& p, int id){
    for(std::size_t i = 0; i < p.battlefield.size(); ++i)
        if (p.battlefield[i].id == id) return static_cast<int>(i);
    
    return -1;
}
void combat_damage_step(Battle& b){
    const int attacker_side = b.active_player;
    const int defender_side = 1 - b.active_player;
    const Player& attacking_player = b.players[attacker_side];
    const Player& defending_player = b.players[defender_side];

    for (const permanent& attacker : attacking_player.battlefield){
        if (!attacker.attacking) continue;
        const int power = attacker.source.power.value_or(0);

        if(!attacker.blocked){
            mark_damage(b, target{defender_side, -1}, power);
            continue;
        }

        for(std::size_t j = 0; j < defending_player.battlefield.size(); ++j)
            if (defending_player.battlefield[j].blocking_id == attacker.id)
                mark_damage(b, target{defender_side, static_cast<int>(j)}, power);
    }

    for (const permanent& blocker : defending_player.battlefield){
            if(blocker.blocking_id == -1) continue; 
            const int slot = index_of(attacking_player, blocker.blocking_id);
            if(slot != -1)
                mark_damage(b, target{attacker_side, slot}, blocker.source.power.value_or(0));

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
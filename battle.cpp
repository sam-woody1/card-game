#include "battle.h"
#include "player.h"

bool play_card(Battle& battle, int hand_index){

    // if mana cost is less than mana pool you can play it
    //then move the creature to the battle field
    //or move the spell to the graveyard

    return false; // placeholder until implemented
}

void lose_game(Battle& b, int loser){
    if(b.step ==turn_step::game_over) return;
    b.winner = 1 - loser; 
    b.step = turn_step::game_over;
}
void check_state_based_actions(Battle& b){
    // both players at 0 or less at the same moment is a draw
    const bool p0_out = b.players[0].life <= 0;
    const bool p1_out = b.players[1].life <= 0;
    if (p0_out && p1_out && b.step != turn_step::game_over) {
        b.winner = draw_result;
        b.step = turn_step::game_over;
    } else if (p0_out) {
        lose_game(b, 0);
    } else if (p1_out) {
        lose_game(b, 1);
    }

    for (int i = 0; i < 2; i++){
        Player& p = b.players[i];

        for(std::size_t j = 0; j < p.battlefield.size(); ){
            const permanent& perm = p.battlefield[j];
            const auto& tough = perm.source.toughness;
            if (tough && perm.damage_marked >= *tough){
                p.graveyard.push_back(perm.source);
                p.battlefield.erase(p.battlefield.begin() + j);
            }else{
                ++j;
            }
        }
    }
}

void deal_damage(Battle& battle, const target& t, int amount){
    if (t.player_index < 0 || t.player_index > 1) return;   // invalid target: ignore
    Player& p = battle.players[t.player_index];

    if (t.permanent_index == -1) {
        lose_life(p, amount);
    } else {
        if (t.permanent_index < 0 ||
            static_cast<std::size_t>(t.permanent_index) >= p.battlefield.size()) return;   // invalid target: ignore
        p.battlefield[t.permanent_index].damage_marked += amount;
    }
    check_state_based_actions(battle);
}

static void untap_step(Battle& b){
    b.turn_number++; 
    for(permanent& c : b.players[b.active_player].battlefield){
        c.tapped = false; 
        c.summoning_sick = false; 
    }
}

static void draw_step(Battle& b) { 
    if(b.turn_number == 1) return;
    if (!Draw_card(b.players[b.active_player])) lose_game(b, b.active_player);
}

static void cleanup_step(Battle& b){
    Player& p = b.players[b.active_player];
    while (p.hand.size() > 7){
        p.graveyard.push_back(p.hand.back());
        p.hand.pop_back();
    }
    for (Player& pl : b.players)
        for(permanent& c : pl.battlefield) c.damage_marked = 0; 
}

static void enter_step (Battle& b){
    switch(b.step){
        case turn_step::untap: untap_step(b); break;
        case turn_step::draw: draw_step(b); break; 
        case turn_step::combat_damage: /*resolve conbat*/ break; 
        case turn_step::cleanup: cleanup_step(b); break;
        default: break;
    }
}

void advance_step(Battle& b){
    if(b.step == turn_step::game_over) return; 

    for(Player& p : b.players) p.mana = mana_pool{};

    if(b.step == turn_step::cleanup){
        b.active_player = 1 - b.active_player; 
        b.step = turn_step::untap;
    } else{
        b.step = static_cast<turn_step>(static_cast<int>(b.step) + 1);
    }
    
    enter_step(b);
}

void start_battle(Battle& b){
    b.active_player = 0; 
    b.turn_number = 0; 
    b.winner = -1; 
    b.step = turn_step::untap;
    enter_step(b);
}

bool tap_for_mana(Battle& b, int player_index, int permanent_index){
    if (player_index < 0 || player_index > 1) return false; 
    Player& p = b.players[player_index];

    if(permanent_index < 0 || 
        static_cast<std::size_t>(permanent_index) >= p.battlefield.size()) return false;
    permanent& land = p.battlefield[permanent_index];

    if (land.tapped) return false;
    if (land.source.produces.mana_value() == 0) return false;

    land.tapped = true;
    add_mana (p.mana, land.source.produces);
    return true;
}

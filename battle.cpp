#include "battle.h"
#include "player.h"

void start_turn(Battle& battle){
    if (battle.phase != turn_phase::awaiting_start) {
        return;
    }

    battle.turn_number++;
    Player& active_player = battle.players[battle.active_player];

    // empty the mana pool
    active_player.mana = mana_pool{};

    // untap step: untap permanents, creatures we've controlled since
    // the start of this turn are no longer summoning sick
    for (creature_in_play& c : active_player.battlefield) {
        c.tapped = false;
        c.summoning_sick = false;
    }

    // upkeep step

    // draw step
    if (battle.turn_number != 1 && !Draw_card(active_player)) {
        battle.winner = 1 - battle.active_player;
        battle.phase = turn_phase::finished;
        return;
    }

    battle.phase = turn_phase::active;
}

void end_turn(Battle& battle){
    if (battle.phase != turn_phase::active) {
        return;
    }

    Player& active_player = battle.players[battle.active_player];

    // cleanup step: discard down to maximum hand size
    
    while (active_player.hand.size() > 7) {
        active_player.graveyard.push_back(active_player.hand.back());
        active_player.hand.pop_back();
    }

    // cleanup step
    for (Player& p : battle.players) {
        for (creature_in_play& c : p.battlefield) {
            c.damage_marked = 0;
        }
    }

    // mana empties between steps
    active_player.mana = mana_pool{};

    // pass the turn (toggles 0 <-> 1)
    battle.active_player = 1 - battle.active_player;
    battle.phase = turn_phase::awaiting_start;
}

bool play_card(Battle& battle, int hand_index){

    // if mana cost is less than mana pool you can play it
    //then move the creature to the battle field
    //or move the spell to the graveyard

    return false; // placeholder until implemented
}

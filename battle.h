#pragma once

#include "player.h"
#include "mana.h"
enum class turn_step {
    untap, upkeep, draw, 
    main1, 
    begin_combat, declare_attackers, declare_blockers, combat_damage, end_combat,
    main2, 
    end, cleanup, 
    game_over
};

struct Battle {
    Player players [2];

    int active_player = 0;
    int turn_number = 0;      // incremented at the start of each turn
    turn_step step = turn_step::untap;
    int winner = -1;          // index of the winning player, -1 if none yet, draw_result (-2) for a draw
};

constexpr int draw_result = -2;

struct target {
    int player_index;
    int permanent_index = -1;
};

void advance_step(Battle& b);
void lose_game(Battle& b, int loser);
void deal_damage(Battle& battle, const target& t, int amount);
bool play_card(Battle& battle, int hand_index);
void start_battle(Battle& b);
bool tap_for_mana (Battle& b, int permanent_index); 
bool play_card(Battle& b, int hand_index); 


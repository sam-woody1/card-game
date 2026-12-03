#pragma once

#include "player.h"

enum class turn_phase {
    awaiting_start,
    active, 
    finished
};

struct Battle {
    Player players [2];

    int active_player = 0;
    int turn_number = 0;      // incremented at the start of each turn
    turn_phase phase = turn_phase::awaiting_start;
    int winner = -1;          // index of the winning player, -1 if none yet
};


void start_turn(Battle& battle);
void end_turn(Battle& battle);
bool play_card(Battle& battle, int hand_index);

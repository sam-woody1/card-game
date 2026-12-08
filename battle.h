#pragma once

#include "player.h"
#include <random>

constexpr int opening_hand_size = 7;
constexpr int max_hand_size = 7;


enum class turn_step {
    opening_hand,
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
    int next_permanent_id = 1;  // next id handed out by enter_battlefield
    std::mt19937 rng;
};

constexpr int draw_result = -2;

struct target {
    int player_index = -1;      // -1 = no target chosen
    int permanent_index = -1;   // -1 = the player, otherwise a permanent on their battlefield
};

void advance_step(Battle& b);
void lose_game(Battle& b, int loser);
void check_state_based_actions(Battle& b);   // players at 0 life lose, damaged creatures die
bool play_card(Battle& b, int player_index, int hand_index,
               const std::vector<target>& targets = {});
void start_battle(Battle& b, std::vector<card> deck0, std::vector<card> deck1, unsigned seed);
bool keep_hand(Battle& b, int player_index);
bool mulligan(Battle& b, int player_index);
bool put_on_bottom(Battle& b, int player_index, std::vector<int> hand_indexes);
bool tap_for_mana (Battle& b, int player_index, int permanent_index);
permanent* find_permanent(Battle& b, int id);   // nullptr if nothing has that id (it left the battlefield)
// deathtouch = the damage comes from a deathtouch source (any amount kills a creature)
void mark_damage(Battle& b, const target& t, int amount, bool deathtouch = false);
int current_power(const Battle& b, const permanent& p);
int current_toughness(const Battle& b, const permanent& p);
bool discard_to_hand_size(Battle& b, std::vector<int> hand_indexes);


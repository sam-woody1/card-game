#include "battle.h"
#include "effects.h"
#include "player.h"
#include "combat.h"
#include <algorithm>
#include <functional>

static bool is_main_phase_of(const Battle& b, int player_index){
    return b.active_player == player_index &&
           (b.step == turn_step::main1 || b.step == turn_step::main2);
}

static bool can_cast_now(const Battle& b, int player_index, const card& c){
    if(c.has_type(card_type::instant)) return true;
    return is_main_phase_of(b,player_index);
}

static void enter_battlefield(Battle& b, int player_index, const card& c,
                              const std::vector<target>& targets = {}){
    permanent perm{c};
    perm.id = b.next_permanent_id++;
    b.players[player_index].battlefield.push_back(perm);
    resolve_effects(b, player_index, c, effect_event::enters, targets);
}

static bool play_land(Battle& b, int player_index, int hand_index){
    Player& p = b.players[player_index];
    if (!is_main_phase_of(b, player_index)) return false; 
    if (p.lands_played_this_turn >= 1) return false; 

    card c = p.hand[hand_index];
    p.hand.erase(p.hand.begin() + hand_index);
    enter_battlefield(b, player_index, c);
    p.lands_played_this_turn++;
    return true;
}

static bool cast_spell(Battle& b, int player_index, int hand_index, const std::vector<target>& targets){
    Player& p = b.players[player_index];
    const card& in_hand = p.hand[hand_index];

    // check everything before changing anything
    if(!can_cast_now(b, player_index, in_hand)) return false;
    if(!targets_are_valid(b, in_hand, targets)) return false;
    if(!pay(p.mana, in_hand.cost)) return false;

    card c = in_hand; 
    p.hand.erase(p.hand.begin() + hand_index);

    if(c.is_permanent()){
        enter_battlefield(b, player_index, c, targets);
    } else {
        resolve_effects(b, player_index, c, effect_event::cast, targets);
        p.graveyard.push_back(c);
    }
    check_state_based_actions(b);
    return true; 
}

// Shuffles the real library in place, using the battle's seeded generator.
static void shuffle_library(Battle& b, Player& p){
    std::shuffle(p.library.begin(), p.library.end(), b.rng);
}

static void draw_cards(Player& p, int count){
    while (count > 0){
        Draw_card(p);
        count--;
    }
}

bool play_card(Battle& b, int player_index, int hand_index, const std::vector<target>& targets){

    if(b.step == turn_step::game_over || b.step == turn_step::opening_hand) return false;
    if(player_index < 0 || player_index > 1) return false;
    Player& p = b.players[player_index];
    if(hand_index < 0 || static_cast<std::size_t>(hand_index) >= p.hand.size()) return false; 

    if(p.hand[hand_index].has_type(card_type::land))
        return play_land(b, player_index, hand_index);
    return cast_spell(b, player_index, hand_index, targets);
}

void lose_game(Battle& b, int loser){
    if(b.step ==turn_step::game_over) return;
    b.winner = 1 - loser; 
    b.step = turn_step::game_over;
}
void check_state_based_actions(Battle& b){
    // both players at 0 or less at the same moment is a draw
    const bool p0_out = b.players[0].life <= 0 || b.players[0].drew_from_empty;
    const bool p1_out = b.players[1].life <= 0 || b.players[1].drew_from_empty;

    if (p0_out && p1_out && b.step != turn_step::game_over) {
        b.winner = draw_result;
        b.step = turn_step::game_over;
    } else if (p0_out) {
        lose_game(b, 0);
    } else if (p1_out) {
        lose_game(b, 1);
    }

    // Creatures that die are remembered here (copies), and their 'dies' effects
    // run only after BOTH loops: resolving calls check_state_based_actions
    // again, which erases from the same vectors these loops are walking.
    struct death { int controller; card source; };
    std::vector<death> died;

    for (int i = 0; i < 2; i++){
        Player& p = b.players[i];

        for(std::size_t j = 0; j < p.battlefield.size(); ){
            const permanent& perm = p.battlefield[j];
            const bool is_creature = perm.source.has_type(card_type::creature);
            const bool lethal = is_creature &&
                (perm.damage_marked >= current_toughness(b, perm) || perm.hit_by_deathtouch);
            if (lethal || perm.destroyed) {
                // copy BEFORE erasing: after the erase 'perm' is a different permanent
                if (is_creature) died.push_back(death{i, perm.source});   // only creatures "die"
                p.graveyard.push_back(perm.source);
                p.battlefield.erase(p.battlefield.begin() + j);
            }else{
                ++j;
            }
        }
    }

    // A dies effect can kill more creatures; the check_state_based_actions call
    // inside resolve_effects handles those (their own 'dies' fire there). It
    // always ends: each round only acts on creatures that have just been removed.
    for (const death& d : died) {
        if (b.step == turn_step::game_over) break;   // nothing happens after the game ends
        resolve_effects(b, d.controller, d.source, effect_event::dies, {});
    }
}

static void untap_step(Battle& b){
    b.turn_number++; 
    for(permanent& c : b.players[b.active_player].battlefield){
        c.tapped = false; 
        c.summoning_sick = false; 
    }
    b.players[b.active_player].lands_played_this_turn = 0;

}

static void draw_step(Battle& b) { 
    if(b.turn_number == 1) return;
    if(!Draw_card(b.players[b.active_player])) b.players[b.active_player].drew_from_empty = true;
    check_state_based_actions(b);
}

// Discarding down to max_hand_size is the player's choice: see discard_to_hand_size.
static void cleanup_step(Battle& b){
    for (Player& pl : b.players)
        for(permanent& c : pl.battlefield){
            c.damage_marked = 0;
            c.hit_by_deathtouch = false;
            c.power_bonus = 0;
            c.toughness_bonus = 0;
        }
}

static void upkeep_step(Battle& b){
    std::vector<card> check;
    for (const permanent& perm : b.players[b.active_player].battlefield){
        check.push_back(perm.source);
    }

    for(const card& d : check){
        resolve_effects(b, b.active_player, d, effect_event::upkeep, {});
    }
    
}

static void enter_step (Battle& b){
    switch(b.step){
        case turn_step::untap: untap_step(b); break;
        case turn_step::upkeep: upkeep_step(b); break;
        case turn_step::draw: draw_step(b); break; 
        case turn_step::combat_damage: combat_damage_step(b); break;
        case turn_step::end_combat: end_combat_step(b); break;
        case turn_step::cleanup: cleanup_step(b); break;
        default: break;
    }
}

static bool is_choosing_hand(const Battle& b, int player_index){
    if(b.step != turn_step::opening_hand) return false; 
    if(player_index < 0 || player_index > 1) return false;
    if(b.players[player_index].kept_hand) return false;
    return true;
}


void advance_step(Battle& b){
    // opening_hand ends only through keep_hand, never by advancing
    if(b.step == turn_step::game_over || b.step == turn_step::opening_hand) return;
    // cleanup waits until the active player has discarded down to max_hand_size
    if(b.step == turn_step::cleanup && b.players[b.active_player].hand.size() > static_cast<std::size_t>(max_hand_size)) return;
    for(Player& p : b.players) p.mana = mana_pool{};

    if(b.step == turn_step::cleanup){
        b.active_player = 1 - b.active_player; 
        b.step = turn_step::untap;
    } else{
        b.step = static_cast<turn_step>(static_cast<int>(b.step) + 1);
    }
    
    enter_step(b);
}

void start_battle(Battle& b, std::vector<card> deck0, std::vector<card> deck1, unsigned seed){
    b = Battle{};
    b.rng.seed(seed);
    b.players[0].library = std::move(deck0);
    b.players[1].library = std::move(deck1);
    for (Player& p : b.players) {
        shuffle_library(b, p);
        draw_cards(p, opening_hand_size);
    }
    b.step = turn_step::opening_hand;
}

bool tap_for_mana(Battle& b, int player_index, int permanent_index){
    if (b.step == turn_step::opening_hand) return false;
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

// Use the pointer right away; don't store it (removing a permanent can invalidate it).
permanent* find_permanent(Battle& b, int id){
    for(Player& p : b.players)
        for(permanent& perm: p.battlefield)
            if(perm.id == id) return &perm;

    return nullptr;
}

void mark_damage(Battle& b, const target& t, int amount, bool deathtouch) {
    if (amount <= 0) return;    // negative power deals no damage (it never heals)
    Player& p = b.players[t.player_index];
    if (t.permanent_index == -1) {
        lose_life(p, amount);   // deathtouch only matters for creatures
    } else {
        permanent& perm = p.battlefield[t.permanent_index];
        perm.damage_marked += amount;
        if (deathtouch) perm.hit_by_deathtouch = true;
    }
}

int current_power(const Battle& b, const permanent& p){
    (void)b;    // unused for now; later: "your creatures get +1/+1" looks at the battlefield
    return p.source.power.value_or(0) + p.power_bonus;
}

int current_toughness(const Battle& b, const permanent& p){
    (void)b;
    return p.source.toughness.value_or(0) + p.toughness_bonus;
}

bool mulligan(Battle& b, int player_index){
    if(!is_choosing_hand(b, player_index)) return false;
    Player& p = b.players[player_index];
    if(p.mulligans >= opening_hand_size) return false; 
    p.library.insert(p.library.end(), p.hand.begin(), p.hand.end());
    p.hand.clear();
    shuffle_library(b, p);
    draw_cards(p, opening_hand_size);
    p.mulligans += 1;
    return true;
}
bool discard_to_hand_size(Battle& b, std::vector<int> hand_indexes){
    if(b.step != turn_step::cleanup) return false;
    Player& p = b.players[b.active_player];
    if(p.hand.size() <= static_cast<std::size_t>(max_hand_size)) return false;   // nothing to discard
    const std::size_t extra = p.hand.size() - max_hand_size;
    if(hand_indexes.size() != extra) return false;   // must discard exactly the extra cards

    for (int index : hand_indexes) {
        if(index < 0 || static_cast<std::size_t>(index) >= p.hand.size()) return false;
    }

    for(std::size_t i = 0; i < hand_indexes.size(); ++i)
        for (std::size_t j = 0; j < i; ++j)
            if (hand_indexes[i] == hand_indexes[j]) return false; 

    std::sort(hand_indexes.begin(), hand_indexes.end(), std::greater<int>());

    for (int index : hand_indexes) {
        card c = p.hand[index];
        p.hand.erase(p.hand.begin() + index);
        p.graveyard.push_back(c);   // end of the vector = top of the graveyard
    }
    return true;
}

bool put_on_bottom(Battle& b, int player_index, std::vector<int> hand_indexes){
    if(!is_choosing_hand(b, player_index)) return false;
    Player& p = b.players[player_index];
    if (hand_indexes.size() != static_cast<std::size_t>(p.mulligans)) return false; 
    for (int index : hand_indexes) {
        if(index < 0 || static_cast<std::size_t>(index) >= p.hand.size()) return false;
    }

    for(std::size_t i = 0; i < hand_indexes.size(); ++i)
        for (std::size_t j = 0; j < i; ++j)
            if (hand_indexes[i] == hand_indexes[j]) return false; 

    std::sort(hand_indexes.begin(), hand_indexes.end(), std::greater<int>());

    for (int index : hand_indexes) {
        card c = p.hand[index];
        p.hand.erase(p.hand.begin() + index);
        p.library.insert(p.library.begin(), c);
    }

    return true;
}

bool keep_hand(Battle& b, int player_index){
    if (!is_choosing_hand(b, player_index)) return false; 
    Player& p = b.players[player_index];
    const int required = opening_hand_size - p.mulligans;
    if(p.hand.size() != static_cast<std::size_t>(required)) return false; 
    p.kept_hand = true;
    if (b.players[0].kept_hand && b.players[1].kept_hand){
        b.step = turn_step::untap;
        enter_step(b);
    }
    return true;
}


#include "cards.h"
#include "battle.h"
#include "combat.h"
#include "effects.h"

#include <exception>
#include <iostream>
#include <random>
#include <string>

static void show_hand(const Player& p){
    for(std::size_t i = 0; i < p.hand.size(); ++i){
        std::cout << i << ": " << p.hand[i].card_name;
        if(!p.hand[i].rules_text.empty()) std::cout << " (" << p.hand[i].rules_text << ")";
        std::cout << "\n";
    }
}


static const char* step_name(turn_step s){
    switch(s){
        case turn_step::opening_hand:      return "Opening hand";
        case turn_step::untap:             return "Untap";
        case turn_step::upkeep:            return "Upkeep";
        case turn_step::draw:              return "Draw";
        case turn_step::main1:             return "Main 1";
        case turn_step::begin_combat:      return "Beginning of combat";
        case turn_step::declare_attackers: return "Declare attackers";
        case turn_step::declare_blockers:  return "Declare blockers";
        case turn_step::combat_damage:     return "Combat damage";
        case turn_step::end_combat:        return "End of combat";
        case turn_step::main2:             return "Main 2";
        case turn_step::end:               return "End";
        case turn_step::cleanup:           return "Cleanup";
        case turn_step::game_over:         return "Game over";
    }
    return "?";
}

static bool read_int(int& out){
    while(!(std::cin >> out)){
        if (std::cin.eof()) return false;
        std::cin.clear();               // clear the error so cin works again
        std::cin.ignore(1000, '\n');    // throw away the bad line
        std::cout << "Please type a number" << std::endl;
    }
    return true;
}

static void show_battlefield(const Battle& b, const Player& p){
    if(p.battlefield.empty()){
        std::cout << "  (nothing)\n";
        return;
    }
    for(std::size_t i = 0; i < p.battlefield.size(); ++i){
        const permanent& perm = p.battlefield[i];
        std::cout << "  " << i << ": " << perm.source.card_name;
        if(perm.source.has_type(card_type::creature))
            std::cout << " " << current_power(b, perm) << "/" << current_toughness(b, perm);
        if(perm.tapped)    std::cout << " (tapped)";
        if(perm.attacking) std::cout << " (attacking)";
        std::cout << "\n";
    }
}

static void show_mana(const mana_pool& m){
    std::cout << "Mana: W" << m.white << " U" << m.blue << " B" << m.black
              << " R" << m.red << " G" << m.green << " C" << m.colorless << "\n";
}

static void show_board(const Battle& b, int acting){
    std::cout << "\n=== Turn " << b.turn_number << " | Player " << b.active_player
              << "'s turn | " << step_name(b.step) << " ===\n";
    for(int i = 0; i < 2; ++i){
        std::cout << "Player " << i << " (life " << b.players[i].life << ", "
                  << b.players[i].library.size() << " cards in library):\n";
        show_battlefield(b, b.players[i]);
    }
    std::cout << "Player " << acting << "'s hand:\n";
    show_hand(b.players[acting]);
    show_mana(b.players[acting].mana);
}

// Asks for one target per entry in targets_needed. play_card checks they're legal.
static bool read_targets(const card& c, std::vector<target>& targets){
    for(target_kind kind : targets_needed(c)){
        (void)kind;   
        std::cout << "Target: player (0 or 1), then permanent index (-1 = the player): ";
        int target_player, target_permanent;
        if(!read_int(target_player) || !read_int(target_permanent)) return false;
        targets.push_back(target{target_player, target_permanent});
    }
    return true;
}

// One command from the active player. Called again until they type "next".
static bool do_main_phase(Battle& b){
    const int player = b.active_player;
    Player& p = b.players[player];

    std::cout << "Commands: play <hand index>, tap <battlefield index>, next\n> ";
    std::string cmd;
    if(!(std::cin >> cmd)) return false;

    if(cmd == "next"){
        advance_step(b);
    } else if(cmd == "tap"){
        int i;
        if(!read_int(i)) return false;
        if(!tap_for_mana(b, player, i)) std::cout << "Can't tap that.\n";
    } else if(cmd == "play"){
        int i;
        if(!read_int(i)) return false;
        // check the index BEFORE using p.hand[i], or a bad number crashes
        if(i < 0 || static_cast<std::size_t>(i) >= p.hand.size()){
            std::cout << "No card at " << i << ".\n";
            return true;
        }
        std::vector<target> targets;
        if(!read_targets(p.hand[i], targets)) return false;
        if(!play_card(b, player, i, targets)) std::cout << "Can't play that.\n";
    } else {
        std::cout << "Unknown command.\n";
    }
    return true;
}

static bool anyone_can_attack(const Battle& b){
    for(const permanent& perm : b.players[b.active_player].battlefield)
        if(can_attack(perm)) return true;
    return false;
}

static bool do_attacks(Battle& b){
    if(!anyone_can_attack(b)){       // nothing can attack: don't ask
        advance_step(b);
        return true;
    }
    show_board(b, b.active_player);
    std::cout << "How many attackers? (0 = no attack) ";
    int count;
    if(!read_int(count)) return false;

    std::vector<int> attackers;
    for(int i = 0; i < count; ++i){
        std::cout << "Attacker's battlefield index: ";
        int index;
        if(!read_int(index)) return false;
        attackers.push_back(index);
    }

    // only move on if it worked; otherwise the loop asks again
    if(declare_attackers(b, attackers)) advance_step(b);
    else std::cout << "Can't attack with those.\n";
    return true;
}

// Cleanup: if the active player has too many cards, they choose what to discard.
static bool do_discard(Battle& b){
    const Player& p = b.players[b.active_player];
    if(p.hand.size() <= static_cast<std::size_t>(max_hand_size)){
        advance_step(b);             // nothing to discard
        return true;
    }
    const std::size_t extra = p.hand.size() - static_cast<std::size_t>(max_hand_size);
    std::cout << "\nPlayer " << b.active_player << ", you have " << p.hand.size()
              << " cards. Discard " << extra << ":\n";
    show_hand(p);

    std::vector<int> picks;
    for(std::size_t i = 0; i < extra; ++i){
        int index;
        if(!read_int(index)) return false;
        picks.push_back(index);
    }
    // on success the hand is now small enough, and the next pass of the loop advances
    if(!discard_to_hand_size(b, picks)) std::cout << "Invalid choice, try again.\n";
    return true;
}

static bool anyone_attacking(const Battle& b){
    for(const permanent& perm : b.players[b.active_player].battlefield)
        if(perm.attacking) return true;
    return false;
}

static bool do_blocks(Battle& b){
    if(!anyone_attacking(b)){        
        advance_step(b);
        return true;
    }
    const int defender = 1 - b.active_player;
    const Player& attacking_player = b.players[b.active_player];
    show_board(b, defender);

    std::cout << "Player " << defender << ", how many blockers? (0 = no blocks) ";
    int count;
    if(!read_int(count)) return false;

    std::vector<block> blocks;
    for(int i = 0; i < count; ++i){
        std::cout << "Your blocker's index, then the attacker's index: ";
        int blocker_index, attacker_index;
        if(!read_int(blocker_index) || !read_int(attacker_index)) return false;
        // it came from the keyboard, so check it before using it
        if(attacker_index < 0 ||
           static_cast<std::size_t>(attacker_index) >= attacking_player.battlefield.size()){
            std::cout << "No attacker at " << attacker_index << ".\n";
            return true;   // asked again next time round
        }
        // block wants the attacker's id, not its index
        blocks.push_back(block{blocker_index, attacking_player.battlefield[attacker_index].id});
    }

    if(declare_blockers(b, blocks)) advance_step(b);
    else std::cout << "Can't block like that.\n";
    return true;
}

int main(){
    std::vector<card> deck0;
    std::vector<card> deck1;
    try {
        deck0 = load_deck("cards.db", "Red Green Starter");
        deck1 = load_deck("cards.db", "Red Green Starter");
    } catch (const std::exception& e){
        std::cout << "Could not load deck: " <<e.what() << "\n";
        return 1;
    }
    Battle b;
    start_battle(b, deck0, deck1, std::random_device{}());

    while(b.step ==turn_step::opening_hand){
        for(int player = 0; player < 2; ++player){
            if(b.players[player].kept_hand) continue;
            std::cout << "Player " << player << ":\n";
            show_hand(b.players[player]);
            std::cout << "(k)eep or (m)ull" <<std::endl;
            char choice;
            if(!(std::cin >> choice)) return 1;     // input ended: stop instead of looping forever
            if(choice == 'm'){
                mulligan(b, player);
            }
            else if (choice == 'k'){
                if(b.players[player].mulligans > 0){
                    show_hand(b.players[player]);
                    std::vector<int> picks;
                    std::cout << "Choose " << b.players[player].mulligans << " card(s) to put on the bottom:\n";
                    for(int i = 0; i < b.players[player].mulligans; ++i){
                        int index;
                        if(!read_int(index)) return 1;   // asks again if they type a letter
                        picks.push_back(index);
                    }
                    if(!put_on_bottom(b, player, picks)){
                        std::cout << "Invalid choice, try again.\n";
                        continue;   // skip keep_hand; they get asked again next round
                    }
                }
                keep_hand(b, player);
            }
        }   
    }
    while (b.step != turn_step::game_over){
        bool ok = true;
        switch(b.step){
            case turn_step::main1:
            case turn_step::main2:
                show_board(b, b.active_player);
                ok = do_main_phase(b);
                break;
            case turn_step::declare_attackers:
                ok = do_attacks(b);  // shows the board itself, if anything can attack
                break;
            case turn_step::declare_blockers:
                ok = do_blocks(b);   // shows the board itself, for the defender
                break;
            case turn_step::cleanup:
                ok = do_discard(b);  // advance_step won't leave cleanup until the hand is small enough
                break;
            default:                 // no decision needed in this step
                advance_step(b);
                break;
        }
        if(!ok) return 1;            // input ended
    }

    if(b.winner == draw_result) std::cout << "Draw!\n";
    else std::cout << "Player " << b.winner << " wins!\n";
}

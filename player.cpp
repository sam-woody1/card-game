#include "player.h"

bool Draw_card (Player& player){
    if (player.library.empty()){
        return false;
    }

    player.hand.push_back(player.library.back());
    player.library.pop_back();

    return true;

}

void take_damage(Player& player){
    
}



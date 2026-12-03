#include "cards.h"

#include <exception>
#include <iostream>

int main() {
    try {
        const auto bear = load_card("cards.db", "Grizzly Bear");
        std::cout << bear.card_name << " has mana value "
                  << bear.cost.mana_value() << '\n';
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}

# card-game
card game RPG  


v0.1 pure simple mtg game

Uses state-based-actions after damage and to check if a player loses or a permanent dies 

player.h -> player.cpp contains player object, loosing life, drawing cards 

battle.h -> battle.cpp contains game actions, turn order, dealing damage, statebased actions

cards.db-> cards.h->cards.cpp contain the card library, creates card object, card types, taking cards from the db and making game objects 

mana.h -> mana.cpp : all of the mana/casting logic

effects.h -> effects.cpp : what each effect action does (damage, draw, gain_life, destroy), targeting rules

combat.h -> combat.cpp : attacking, blocking, combat damage

cards.sql : the source of truth for every card and deck (schema + all cards + all decks).
Edit this, never cards.db. cards.db is generated from it and is not committed to git.

tests/tests.cpp : automated tests for the engine

## Setup and build

Run everything from the card-game folder.

1. Compile SQLite once (it's C, so `gcc`, not `g++`). This makes sqlite3.o:

       gcc -c sqlite3.c -o sqlite3.o

2. Build cards.db from cards.sql. Do this again every time you edit cards.sql.
   This needs sqlite3.exe (the SQLite command-line tool). It isn't committed,
   because .gitignore skips *.exe; on a new machine, get it from the
   "sqlite-tools" download on sqlite.org.

       .\sqlite3.exe -bail cards.db ".read cards.sql"

3. Build the game:

       g++ -std=c++17 main.cpp battle.cpp player.cpp cards.cpp mana.cpp effects.cpp combat.cpp sqlite3.o -o card-game.exe

## Tests

Build and run the tests after every change to the engine:

    g++ -std=c++17 -I . tests/tests.cpp battle.cpp player.cpp cards.cpp mana.cpp effects.cpp combat.cpp sqlite3.o -o tests/tests.exe
    .\tests\tests.exe

It prints any failing check with its line number, then "N passed, M failed".
To add a test, write a new `test_...` function in tests/tests.cpp and call it from `main`.

## Decks

Decks live in cards.sql in two tables:

- `decks` : one row per deck (id, name)
- `decks_cards` : one row per card in a deck, with how many copies (`count`)

Add cards to a deck by name, so a typo stops the rebuild with an error
instead of silently leaving the card out:

    INSERT INTO decks_cards VALUES (1, (SELECT id FROM cards WHERE name = 'Forest'), 10);

`load_deck(database_path, deck_name)` (cards.cpp) returns every copy of every
card in the deck, e.g. 10 Forests = 10 separate cards.

## Starting a game

1. `start_battle(b, deck0, deck1, seed)` resets the battle, shuffles both
   libraries and draws 7 cards each. The step is now `opening_hand`.
   The same seed always gives the same shuffle (handy for tests);
   use `std::random_device{}()` for real games.
2. Each player either:
   - `mulligan(b, player)` : hand goes back, shuffle, draw a new 7, or
   - keeps. After N mulligans they first call `put_on_bottom(b, player, {indexes})`
     with N hand indexes, then `keep_hand(b, player)`.
3. Once both players have kept, turn 1 starts (untap step).

The engine never asks questions itself: main.cpp (or an AI or a test) asks
"keep this hand?" and calls these functions.

Library order: `library.back()` is the top (`Draw_card` takes from there),
`library.front()` is the bottom.

## Status

Working: casting, lands and mana, damage/draw/gain_life/destroy effects,
combat with flying/haste/vigilance/trample/deathtouch, `enters`/`dies`/`upkeep`/`attacks` triggers (no chosen targets yet for the last three), state-based actions, deck loading,
shuffle and draw, mulligan, put_on_bottom and keep_hand, and a playable
two-player text game in main.cpp.

## Playing

Run card-game.exe from the card-game folder (it looks for cards.db there).
Both players share the keyboard.

- Opening hand: `k` to keep, `m` to mulligan, then the indexes of the cards to put on the bottom
- Main phases: `play <hand index>`, `tap <battlefield index>`, `next` (moves on; unused mana is lost)
- Targets: player (0 or 1), then permanent index (-1 = the player)
- Attacking: how many attackers, then their battlefield indexes (0 = no attack)
- Blocking: how many blockers, then for each: your blocker's index, the attacker's index
- End of turn: with more than 7 cards in hand, type the indexes of the cards to discard

Only the active player acts in main phases (no instants on the opponent's turn yet).

To do:
- instants on the opponent's turn (priority)
- Chosen targets for `dies`/`upkeep`/`attacks` triggers (needs a "pending trigger" list, the first step toward the stack)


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

cards.sql : the source of truth for every card (schema + all cards). Edit this, not cards.db, then rebuild:

    .\sqlite3.exe -bail cards.db ".read cards.sql"

Build:

    g++ -std=c++17 main.cpp battle.cpp player.cpp cards.cpp mana.cpp effects.cpp combat.cpp sqlite3.o -o card-game.exe






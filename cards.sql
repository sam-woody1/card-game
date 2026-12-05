

BEGIN TRANSACTION;

DROP TABLE IF EXISTS card_keywords;
DROP TABLE IF EXISTS card_effects;
DROP TABLE IF EXISTS card_types;
DROP TABLE IF EXISTS cards;

-- ---------------------------------------------------------------------------
-- Schema
-- ---------------------------------------------------------------------------

-- One row per card.
--   mana_cost : "{1}{G}"-style; '' for free (lands). Symbols: W U B R G C, or a number.
--   rules_text: just for duspaly
--   power/toughness: creatures only, NULL otherwise.
--   produces  : mana made when tapped, e.g. '{G}'; NULL if it makes none.
CREATE TABLE cards (
    id         INTEGER PRIMARY KEY,
    name       TEXT NOT NULL UNIQUE,
    mana_cost  TEXT NOT NULL DEFAULT '',
    rules_text TEXT NOT NULL DEFAULT '',
    power      INTEGER,
    toughness  INTEGER,
    produces   TEXT
);

-- One row per type a card has.
--   type: Creature, Instant, Sorcery, Land, Artifact, Enchantment
CREATE TABLE card_types (
    card_id INTEGER NOT NULL REFERENCES cards(id),
    type    TEXT    NOT NULL,
    PRIMARY KEY (card_id, type)
);

-- What a card DOES: one row per effect, carried out in `position` order.
--   event : cast, enters, dies, upkeep, attacks
--   action: damage, draw, gain_life, destroy
--   amount: how much (damage, cards, life); must be > 0 for those three
--   target: chosen by the player -> any (player or creature), creature, player
--           worked out by the game -> you, opponent, each_creature, each_opponent
CREATE TABLE card_effects (
    card_id  INTEGER NOT NULL REFERENCES cards(id),
    position INTEGER NOT NULL,
    event    TEXT    NOT NULL,
    action   TEXT    NOT NULL,
    amount   INTEGER NOT NULL DEFAULT 0,
    target   TEXT    NOT NULL DEFAULT 'none',
    PRIMARY KEY (card_id, position)
);

-- Keywords: flying, haste, trample, vigilance, deathtouch
CREATE TABLE card_keywords (
    card_id INTEGER NOT NULL REFERENCES cards(id),
    keyword TEXT    NOT NULL,
    PRIMARY KEY (card_id, keyword)
);

-- ---------------------------------------------------------------------------
-- Cards: keep each card's rows together.
-- ---------------------------------------------------------------------------

-- Grizzly Bear: {1}{G} Creature 2/2
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness, produces)
    VALUES (1, 'Grizzly Bear', '{1}{G}', '', 2, 2, NULL);
INSERT INTO card_types VALUES (1, 'Creature');

-- Lightning Bolt: {R} Instant, 3 damage to any target
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness, produces)
    VALUES (2, 'Lightning Bolt', '{R}', 'Deal 3 damage to a target.', NULL, NULL, NULL);
INSERT INTO card_types VALUES (2, 'Instant');
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (2, 1, 'cast', 'damage', 3, 'any');

-- Forest: Land, taps for {G}
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness, produces)
    VALUES (3, 'Forest', '', '', NULL, NULL, '{G}');
INSERT INTO card_types VALUES (3, 'Land');

-- Mountain: Land, taps for {R}
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness, produces)
    VALUES (4, 'Mountain', '', '', NULL, NULL, '{R}');
INSERT INTO card_types VALUES (4, 'Land');

COMMIT;

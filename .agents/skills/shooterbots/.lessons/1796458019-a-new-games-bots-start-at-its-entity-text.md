---
title: A new game's bots that never pick up have usually not read its entity text
date: 2026-12-05
scope: genres/shooterbots/fighter_setup.cpp
concepts: [items, entity-text, parse_entity_text, bot-module, arsenal, pickups, q3]
---

Seating the shared bots on a new game's rules (a row of the bots' module table, an arsenal, the
pool from the rules' rows), the first run on Quake III Arena's hall fought and fired but took no
item. The arsenal's rows were right; the fighter's item list was empty because
`parse_entity_text` refused the whole text at a `/* ... */` comment (the hall keeps one on
purpose) and `fighter_setup` returns quietly on a refusal. When a game's bots fire but show 0
pickups, print the parse error in `fighter_setup` first: the item rows and the view come after.
The entity reader (`genres/brush/read.cpp`) now skips block comments as the games' own does.
Quake III Arena's jump pads name a target instead of an angle and speed: `push_links` aims the
throw at the target's origin as the top of the arc (`pad_launch`), and a teleporter may land on a
`target_position`.

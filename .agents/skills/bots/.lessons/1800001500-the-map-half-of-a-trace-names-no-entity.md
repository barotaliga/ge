---
title: A bot driven over a map's brushes thinks it flies when the trace names no entity
date: 2026-12-05
scope: games/shooters_edge/games/q3/labs/se_q3_aas_lab.cpp
concepts: [q3-collide, brush-collide, ground-entity, bot-move, lab-world, foresight]
---

- `q3_brush_collide`'s sweep is the map's half of the collision seam: a hit leaves `entity` as
  none (the server's entity layer names the world). Run the game's player move or the bots'
  moving over it alone and `ground_entity` is never set: the bot moves by its air branch, its area
  never updates, and it circles a way's start (q3dm17: 71 of 76 bots lost). A lab or test that
  wires the seam by hand names the world itself on any hit.
- Don't step a bot through the bot map's foresight to judge its moving: the foresight keeps the
  library's own approximations (the ground takes the water friction), so bots slide off ledges
  the game's move would stop them at. Run the hands through `q3_move` over the map's brushes.
- A spawn point can sit in an air pocket of the bot map with no ways out (q3tourney2): route from
  where the player lands, the bot map's standing body dropped to the floor.

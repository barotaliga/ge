---
title: A game that draws its own things hands over what a liquid meets, or its bodies and shots never touch it
date: 2026-12-22
scope: games/shooters_edge/client/world/acid_things.hpp, games/shooters_edge/client/world/world_things.hpp, games/shooters_edge/games/q3/client/q3_strikes.cpp
concepts: [slime, acid, contacts, strikes, things-drawn, quake3, drops, light, lab]
---

Quake's and Quake II's shots all end in `FxFrame` (beams, blows, `liquid_hits`), so one reader sees
them. Quake III's stay in its own scene: with only the shared reader its rails and rockets left the
slime calm, and no test failed. `ThingsDrawn` carries both (`touches`, `strikes`); a new game on that
seam fills them. Two more: drops thrown as plain particles are lit by the open sky's light, so in a
room lit orange they flew orange over a green pool; light them where they are (`world_draw.cpp`'s
`shade`). And a 46 map's leaves say nothing of its liquid and are not cut at it: look a leaf through
from the top. Its open pools are 8 units deep, so stage bodies on the floor, not half sunk.

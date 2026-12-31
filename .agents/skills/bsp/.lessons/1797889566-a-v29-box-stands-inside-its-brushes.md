---
title: A version 29 map's model boxes stand a unit inside its brushes, so a host that traces brushes and touches by box never touches a button
date: 2026-12-21
scope: kits/bsp/cells.cpp, games/shooters_edge/classic/hosted_movers.cpp, games/shooters_edge/games/q2/server/q2_map.cpp
concepts: [model-bounds, cells, touch, func-button, remix, hosted-map]
---

The version 29 file stores each brush model's mins and maxs one unit inside the real brush on every side; a version 38 file stores them exactly. Quake II's server stops a player 1/32 of a unit off the brush and then finds touches by growing his box one unit, so on a Quake map read through `cells_as_brushes` he always fell short of the stored box and no button ever went in. `cells_as_brushes` now ends by widening every model's box to its brushes. A rule that measures a mover by its box must not add Quake II's own 2-unit spread on top for these maps.

Two games' buttons also differ in kind: Quake's push whoever is in the way, Quake II's stop against them. dm2 has one that slides out toward the player, which jams for good if it stops.

To check a mover class on real maps, walk a player into every one of its kind over all the packs' maps, with and without the change. When some miss, look at where the player ended up before blaming the rules: he may have been set down in a wall, or on the far side of it. And check that the target moved, not only that the button changed state.

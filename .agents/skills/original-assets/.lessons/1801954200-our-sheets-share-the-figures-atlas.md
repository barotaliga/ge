---
title: Every sheet of ours shares one 4096 atlas with the game's players; check a game with them all
date: 2026-12-23
scope: games/shooters_edge/client/world_models_read.cpp, games/shooters_edge/client/world_models_items.cpp
concepts: [atlas, skins, sheets, fit_atlas, models-not-drawn, cr_items, quake-2]
---

Each set passed alone; with `cr_items se` in Quake II the items', the arms', the vitals' and the
shots' sheets left no room for the players' figures and the log said "the models' skins do not fit
the atlas; models not drawn". `fit_atlas` now draws the largest of our sheets from their half-size
copies until all goes in. After adding a sheet, run `se-client --remix-items=se` on a Quake II map
and grep its log for `atlas`: a unit test of one set never shows it.

The judge has the same blind spot: it sees only the pairs on its sheets. The large box of bombs
stands in for no file, so no sheet shows it.

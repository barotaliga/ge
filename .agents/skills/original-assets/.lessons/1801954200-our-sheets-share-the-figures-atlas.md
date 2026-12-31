---
title: Every sheet of ours shares one 4096 atlas with the game's players; check a game with them all
date: 2026-12-23
scope: games/shooters_edge/client/world/world_models_read.cpp, games/shooters_edge/client/world/world_models_items.cpp
concepts: [atlas, skins, sheets, fit-atlas, models-not-drawn, cr-items, quake-2, mission-pack]
---

Each set passed alone; with `cr_items se` in Quake II the items', the arms', the vitals' and the
shots' sheets left no room for the players' figures and the log said "the models' skins do not fit
the atlas; models not drawn". `fit_atlas` now draws the largest of our sheets from their half-size
copies until all goes in, a second time at the very end rather than draw no model. After adding a
sheet, run `se-client --remix-items=se` on a Quake II map AND on one of its mission packs' maps (the
pack's folder beside a full `baseq2`: a pack without its base game has too few skins to fill the
atlas, and passed), and grep the log for `atlas`: a unit test of one set never shows it.

The judge has the same blind spot: it sees only the pairs on its sheets. The large box of bombs
stands in for no file, so no sheet shows it.

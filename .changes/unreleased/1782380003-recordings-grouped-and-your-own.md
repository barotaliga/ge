---
type: Added
title: Demos of one match belong together, and the search knows your own
---

The recordings library now tells which demos are one match recorded more than once, and which matches are a series between the same two sides, with the maps each side won. Once a game hands it the names you play under, `demo_find mine`, `is:won`, `is:lost` and `is:drawn` find your own matches, and it counts your wins, losses, frags and deaths by map and by opponent.

A hub's `/v1/demos` tells which game plays each demo (`plays`, and `plays=` keeps one game's), and with `scores=1` the scores too.

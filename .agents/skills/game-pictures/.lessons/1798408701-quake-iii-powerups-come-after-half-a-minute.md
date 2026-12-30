---
title: Quake III's powerups are not on the map before 30 to 60 s, so stage them with --seconds=60
date: 2026-12-27
scope: games/shooters_edge/labs/gpu_se_stage_lab.cpp
concepts: [se-stage, powerup, item, moments, quake-iii]
---

`se-stage --moments=58` with the default `--seconds=2` draws the moment at 2 s without a word: a
moment past the staged time is clamped to it. Quake III first spawns its powerups 30 to 60 s into a
level, so a picture of one is `--seconds=60 --moments=58`; an empty pedestal in the picture is the
item not yet there, not a fault of its drawing. Items that wait nowhere else to be found: q3dm11
haste at -2336 -2208 48, q3dm19 flight at -128 640 -624, q3tourney1 regeneration at 1152 256 72.

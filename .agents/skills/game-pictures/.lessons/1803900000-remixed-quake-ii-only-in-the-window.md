---
title: A remixed Quake II campaign map is pictured in the window, not by se-stage or se-client
date: 2027-01-01
scope: games/shooters_edge/labs/gpu_se_stage_lab.cpp
concepts: [cr-monsters, se-stage, se-client, quake-ii, recipe, basedir, cheats]
---

`se-stage --server="cr_monsters q1"` draws the map's own monsters: the map is rewritten by the window, not
by the server. `se-client --remix-monsters=1` does it for Quake alone. For Quake II run a recipe
(window-recipes): each game's packs in a folder of their own (`fs_basedir_q1`, `_q2`, `_rtcw`; one shared
folder breaks when a game is taken in), a home kept between runs, `cr_monsters <game>` before `map`, a
`sleep` of 75 in software rendering, then `sv cheats 1` before `cmd setpos`.

---
title: Quake II's demo keeps players/ outside its pack
date: 2026-12-24
scope: games/shooters_edge/labs/gpu_se_client_game.cpp
concepts: [quake2-demo, players, figure-missing, se-client]
---

The demo's installer holds `Install/Data/baseq2/players/` beside `pak0.pak`: with the pack alone no player is drawn, whatever
`cr_player` says. Unpack both before a picture of a figure.

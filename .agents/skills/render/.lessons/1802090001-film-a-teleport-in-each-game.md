---
title: How to film somebody coming out of a teleporter in each classic game
date: 2026-12-24
scope: games/shooters_edge/labs/warp_film.hpp, games/shooters_edge/games/q3/labs/gpu_se_q3_world_lab.cpp
concepts: [teleport, film, dry-pad, portal-water, lab, act]
---

Quake and Quake II: `se-client --map=dm3 --views=310,-300,64,190,6 --warp=224,-320,48,45
--warp-teleport=1` (the warp's place is the exit's own origin and angle, its water found or not as in
the game). Quake III Arena: `se-q3-world --figure=sarge --act=+forward --from=<beside the trigger>
--time=12 --act-ms=1100 --shared=1 --film=1 --eyes=<the exit's origin, eye height, its angle>`: `--time`
must be past `--act-ms`, and a start off the platform's edge fails as "the player's own state made no
figure" (they fell). Set `r_living 0`, or a big map's light takes minutes first.

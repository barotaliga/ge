---
title: A door that stands differently at the shot is usually the original's player arriving late, not the door
date: 2026-12-02
scope: .agents/skills/classic-compare/, games/shooters_edge/labs/gpu_se_original_lab.cpp, games/shooters_edge/q2/server/q2_map.cpp
concepts: [doors, enter, staging, trigger, player-entry, pixel-match, q2, door-travel]
---

Quake II's original runs its level while the client connects, so its player acts 1 to 3 s after
the map's start and the doors and relays he sets off run that much later than ours (city1's
relay doors, base2's start doors, mine1's). Dump `--filter=player` and `--filter=func_door` at
close times to see it, pass the lab `--enter`, and take the picture when the door rests. Two more
things found the same way: Quake II's movers measure their travel on bounds a unit wider on
every side, so a door slides 2 units further than its brushes are wide (ours was 2 short), and
the original's frame can carry a faint whole-screen lift (black reads 5 5 5) from about 5 s on
mine1 that ours has not: fit `original = k * ours + c` on a plain wall before blaming the light
(k 1, c 4 is a screen blend; k over 1 is light).

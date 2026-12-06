---
title: A bot map's ways from floor rims, not shared edges: rims in one upright plane, foresight for jumps
date: 2026-12-06
scope: games/shooters_edge/q3/server/q3_botmap_ways.cpp
concepts: [bot-map, aas-build, botmap, ways, reachability, walk-off-ledge, se-q3-botmap, m83c]
---

- The built areas' floors do not share edge numbers where a corner of one lies along an edge of
  the other, so find walks and steps from geometry: a floor rim of one area and one of another
  standing in the same upright plane (both ends within 0.1) and overlapping along it; the rise at
  the overlap's ends says walk, barrier jump, water jump or drop.
- A drop off an edge is found by probing 8 units beyond every floor rim and dropping a ducked box
  1000 units: no shared gap face needed.
- Jumps need the foresight (`q3_aas_predict`) with a contents callback only (the liquids from the
  areas' contents); no world trace is needed while the bot map is built.
- Until clusters exist, put every area in cluster 1 with the areas that have ways numbered first:
  the routing then works on the built map.
- q3dm17 builds its ways in ~22 s in the debug build (105k area pairs looked at, 3.3k jumps
  foreseen).

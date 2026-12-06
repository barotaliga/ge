---
title: A bot map's space from the map compiler's brush tree: grow outward, mend slivers, shut flat leaves
date: 2026-12-06
scope: games/shooters_edge/q3/server/q3_botmap_space.cpp
concepts: [bot-map, aas-build, botmap, presence-box, brush-tree, se-q3-botmap, m83c]
---

- Growing a solid for a box's middle moves each side out by `−Σ n_k·(n_k > 0 ? mins_k : maxs_k)`
  (the floor rises by −mins.z = 24). The other sign grows it the wrong way round: a test with a
  closed room and a crawlway catches it at once.
- The shipped bot maps' ducked box reaches 4 over the origin, not the move's 16
  (`Q3Aas::boxes`). With 16, 17% of q3dm6's shipped areas fell in our solid; with 4, 0.1%.
- `mapc::build_tree` over thousands of grown brushes leaves slivers: open leaves inside a grown
  brush whose piece a cut lost (~300 on q3dm6), and flat leaves (two planes a hair apart) whose
  portals join a room to the void below its floor (~700). Shut flat leaves, then test each open
  leaf's middle (mean of its portals' corners) against the grown brushes' planes.
- Seed the flood from spawn points and items only (raised up to 32 until a standing box fits):
  a `target_location` or `target_position` may sit in a hollow open to the void.
- q3dm17 builds in ~120 s and q3dm6 in ~280 s in the debug (ASan) build; the lab's run is long,
  the smoke run (the brush fixture in 29 and 46) is quick.

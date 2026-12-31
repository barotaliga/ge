---
title: A recording's warmup gives players a stack no match has, so damage is read only from stacks a match can hold
date: 2026-12-04
scope: games/shooters_edge/client/demos/demo_hotspots.cpp
concepts: [hotspots, demo, damage, warmup]
---

Real multiview recordings begin before the match: a match mod's countdown holds every player at
about 2000 health, and the drop to the match's 100 read as one "hurt" of 2000 at each spawn, the
heaviest danger spots on the map. `demo_hotspots` now reads a drop only from a stack of at most
`kHotMostStack` (500). The scripted test match never has a warmup, so only a run over real
recordings shows it: after changing the reader, run `secli hotspots build` on a folder of real
matches and look at the largest `damage` in the `.hot` files before trusting a picture.

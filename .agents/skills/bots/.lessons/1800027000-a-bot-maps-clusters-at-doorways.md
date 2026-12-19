---
title: A built bot map's clusters come from doorways and cut areas, kept only when they part two
date: 2026-12-06
scope: games/shooters_edge/q3/server/q3_botmap_clusters.cpp
concepts: [bot-map, aas-build, botmap, clusters, portals, doorways, union-find, m83c]
---

- No shipped Quake III Arena map file holds cluster-portal brushes: every shipped portal was found
  from the areas' shapes. Many shipped maps have one cluster (q3dm6, q3dm17, q3dm19); q3dm7 has 12.
- The built areas run through most doorways (the floor area in a door opens on four sides, the air
  over it is a separate area), so the two-plane doorway test finds few; grounded cut areas (Tarjan,
  kept on an explicit stack) add the corridors' links. Tuck the non-grounded air over a door into
  the doorway, or its ceiling face is a third plane.
- Give back cut areas before shaped doorways, and the doorways parting the smallest clusters first,
  else a big room's middle strip outlives the real door. The gain rule: keep a portal when 2xy is
  at least every way area (x, y the way areas of the clusters it parts).
- A route asked without a bot's place (`origin` null) keeps the `way` passed in: a test of the
  first way must pass a place.
- Shipped files: version 4 files have no header mask, version 5 mask from byte 8 (kits/gen3/aas.cpp).

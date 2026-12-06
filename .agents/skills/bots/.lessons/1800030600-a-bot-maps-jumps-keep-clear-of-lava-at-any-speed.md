---
title: A built bot map's jumps and drops must keep clear of lava at a speed a bot misjudges
date: 2026-12-06
scope: games/shooters_edge/q3/server/q3_botmap_ways.cpp
concepts: [bot-map, aas-build, botmap, ways, lava, void, jump, walk-off-ledge, m83c, se-q3-brain]
---

- To find why bots lose on a built map, read `se-q3-brain`'s `deaths.world.*` metrics (from the
  match log's `Kill:` lines: `lava`, `hurt` is a void's trigger, `fall`) and its "where the bots
  died" table: the last way each bot took out of a harmless area names the bad way at once. Then
  `se-q3-botmap --probe="x y z;..."` shows the areas there in both files and their ways (ends of
  the non-walks given).
- On q3dm7, drops onto a 25-unit ledge over the lava pit were foreseen landing at the speed the
  builder chose; a bot comes a little slow or fast and burns (2 deaths a match, shipped 0.1).
  Foresee the arc at 0.8 and 1.25 of its speed too, and drop the way if either burns.
- A foreseen fall into a shallow pool stops as a hard landing, not as entering lava: a 0.1 s frame
  falls past the film. Check what the area just above the end holds.
- Dropping every ledge a bot could overshoot at any pace (a stroll to a full run) took q3dm17 from
  6.1 to 4.1 frags: its islands lose their drops to the void and the bots ride more pads. Judge
  each such rule over 16 seeds: q3dm17 swings 3 frags between 8-seed batches.

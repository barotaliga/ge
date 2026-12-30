---
title: A stall at the first use of a pass shows only with an empty shader cache, and a warm-up must draw the pass
date: 2026-12-30
scope: games/shooters_edge/client
concepts: [stall, freeze, first-shot, shader-cache, warm_world, pipeline]
---

- The driver prepares a pass at its first DRAW, not when its pipeline is made, so making every
  pipeline at load doesn't help. `warm_world` draws a shot (`world_draw_warm.cpp`): give a new
  effect of a shot its one sample there, and clear what it leaves.
- A second run hides the stall: the driver keeps its cache on disk. On Mesa run with
  `MESA_SHADER_CACHE_DISABLE=true`, before and after, at the SAME window size.
- `profile 2000` in the console names the zone; the console's own "The picture froze" line
  (`freeze_watch.hpp`) needs no setting and names the passes drawn for the first time.

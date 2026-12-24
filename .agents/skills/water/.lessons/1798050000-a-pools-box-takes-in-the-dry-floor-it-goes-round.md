---
title: A pool's box takes in the dry floor it goes round
date: 2026-12-23
scope: kits/brush/app/pool_cut.cpp, kits/brush/app/bsp_liquids.cpp
concepts: [pool, box, dry, corridor, leak, pool-cut, seam]
---

Water is drawn by boxes on the plan. Where a map has a dry place lower than the level inside a pool's
box (a corridor slantwise through it), the box floods it, walls and all. `cut_to_liquid` cuts the box.

- Ask the map's tree on both sides of the level: open over it and no liquid under it is dry; solid is
  hidden, and a piece may run on into it, so a slanted wall takes the stairs.
- What is worked out for a pool (its site, its open sky, its paint, the fetch its waves grow over)
  is the whole pool's (`LiquidWorld::pools`), never a piece's: a small piece would lie calmer than
  its neighbour and show a seam.
- A list with room for only the first few bodies takes the nearest: one pool may be thirty of them.
- Sweep every map before and after: 27 of 234 changed, and rounding at a pool's edge had to be told
  from a dry place (three cells across).
- Lava's joints: a sliver that swells shows dark steps at a grazing eye and none from overhead, so
  judge a joint along the surface. And a lava's heat haze knows only `kLiquidOthers` other bodies;
  past them it draws the scene's copy over a neighbour, a hole in the lava. `r_heathaze 0` tells.

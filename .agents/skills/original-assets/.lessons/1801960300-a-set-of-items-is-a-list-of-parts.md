---
title: A new set of pick-ups is a list of parts on the kit, and grooves thinner than its cell are paint
date: 2026-12-24
scope: games/shooters_edge/content/kit, games/shooters_edge/content/models
concepts: [pickup, item-bake, fittings, decimate, fine, texel-density, sheet, preview]
---

`content/kit/item-bake.py` makes a set of pick-ups from a list of `fittings.Part`: an item's sculpt,
box, cell, triangles, sheet, share, dye and what burns in it. The powers were eleven functions and no
new bake code. `ITEM_ONLY=<names> ITEM_SIZE=256 ITEM_CELL=2` bakes some of them in seconds.

- **A groove narrower than the cell tears the mesh** and the cutting down then folds it flat (the
  surgeon's box lost its planks). Mark it `fine=True`: it is left out of the mesh and painted, with
  its height in the normal map.
- **A sheet's texels are shared out**: three more items on one sheet put the first ones under the test's 200
  a metre. Move items between sheets before raising a share, and keep what one game lays down on
  one sheet, so it loads one picture.
- **Things that glow in their carrier's light** tell a power from an item, better than a halo.

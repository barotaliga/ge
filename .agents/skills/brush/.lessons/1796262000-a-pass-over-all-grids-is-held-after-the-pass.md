---
title: A pass that changes 46's patch grids after the cut is held to the original after its passes, and a look that rebuilds a grid replays it
date: 2026-12-03
scope: genres/brush/patch_seams.cpp, genres/brush/app/material_scene.cpp, porting/parity/q3-patches/run.sh
concepts: [patch, seam, stitch, thinning, level-of-detail, parity, colours, similarity]
---

What closing the seams between curved patches and thinning them by distance taught:

- **Hold the grids where the renderer reads them.** The cut alone matched to the bit and still
  drew a few pixels off: the original changes the grids twice more after the cut (lines added
  where a neighbour has a point between two of a grid's own; levels shared across an edge) and
  thins by a rule its last load step changes (the row levels end up all zero: rows always stay).
  The parity driver now prints the grids after every pass; a difference in what a later step
  reads is found there, not in the picture.
- **A read past a table is a fact to settle, not to copy.** Walking a border backwards, the
  original takes a line's level from one place past the table. The driver zeroes its allocations
  so the answer is a number (0), and ours writes that number.
- **Whatever rebuilds a grid replays the pass.** The scene blends a patch's colours again from
  brightened control colours; with lines added to the stored grid its fresh cut no longer had
  the grid's size and the patch silently kept colours brightened after the blend. It now runs `close_patch_seams` over
  its own cuts when any size differs. Anything else that cuts a patch again owes the same.
- **A thinned draw shares the scene's vertices.** Leaving columns out is a new index list over
  the same vertices (`patch_mesh_indices` with the kept columns), written a frame into the
  frame's own index buffer; no vertex is copied.
- **The similarity check runs against every source the session has read, the maths file too.**
  A cross product written as three lines fails against it wherever it stands (it did in code
  already merged); the cyclic form (`after = (i + 1) % 3, before = (i + 2) % 3`) gives the same
  bits and passes.
- **Sight changes the picture, not only the cost.** Drawing every surface and trusting the
  depth buffer drew a far foggy patch through a gap that the map's visibility data hides; the
  original leaves it out. Score a view again after any change to what is drawn, even one meant
  to be invisible, and give a lab a switch for the old way (`--sight=0`) so the saving has a
  number.

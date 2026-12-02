---
title: A surface nearer than the view model's guard covers the gun; a wet draw lifts its depth per pixel
date: 2026-12-02
scope: engine/render/viewmodel.wgsl
concepts: [viewmodel, held-weapon, water, liquid, waterline, depth-range, guard, frag-depth, wet]
---

The view-model pass squeezes the gun's depth into [near / guard, 1], so anything of the world
nearer than the guard (0.25 m) covers it. A water surface a player wades in is drawn before the
gun and lies centimetres under the eye, so every gun pixel under the waterline lost the depth
test. The fix is per draw, not per pass: a draw that names the liquid (`HeldDraw::liquid`) uses
the second pipeline (`vs_wet`, `fs_wet`), which writes `frag_depth = depth + s * (1 - depth)`,
`s` the surface's own depth where the pixel's ray crosses it. That keeps the gun's own order (it
is monotone in the dry depth), unlike a constant depth, under which the first triangle drawn wins.
The dry pipeline writes no `frag_depth` and is untouched, so a draw with no liquid keeps its bits
and its early depth test. Take a derivative (`fwidth`) before any branch on the draw's data: the
draw's index is a flat varying, so a branch on it makes the control flow non-uniform. The
`gpu-viewmodel` lab's `wading` shot pictures it.

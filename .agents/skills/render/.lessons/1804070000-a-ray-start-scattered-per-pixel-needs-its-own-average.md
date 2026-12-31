---
title: A march's scattered start needs an average of its own where the pass is reactive
date: 2026-12-31
scope: engine/render
concepts: [explosion, raymarch, dither, crosshatch, taa, reactive-mask, upsample]
---

- A pass that marks itself reactive gets no help from the TAA, so noise put in for the TAA to average
  stays on the screen as a lattice of dots. Average it in the frame: interleaved gradient noise is
  even over any 3 x 3 rays, so a box three wide takes it out.
- A lab still that settles over several frames hides this. Judge a march from one frame of a game
  (`se-stage --moments`), enlarged without smoothing.
- Depth-aware weights that compare a neighbour's depth with the pixel's own turn a slanted floor's
  rows away and leave streaks. Compare with the pixel's plane carried to the neighbour.
- The software adapter books a pass's late pixels on whatever follows: a pass's timestamps can read a
  tenth of the truth. `gpu-explosion`'s `cpu.*` (processor time of the whole frame) is what to compare.

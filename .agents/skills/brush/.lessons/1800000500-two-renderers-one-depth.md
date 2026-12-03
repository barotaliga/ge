---
title: Stages played over another renderer's frame meet its depth only if they draw its geometry
date: 2026-12-03
scope: genres/brush/app/material_over.cpp
concepts: [over-pass, depth-bias, slope-scale, patch, level-of-detail, frame-clip-rows, played-over]
---

The modern look draws a 46 map with one renderer and plays the materials' own stages over it
with another, tested against the first one's depth. Three things made the second fail the test
where it should pass:

- **Its own projection.** The stages must be placed by the frame's matrix (`frame_clip_rows`),
  not by a matrix of their own built from the same eye: two routes round differently.
- **A patch thinned by distance.** The classic picture drops a far patch's columns; the frame
  draws every patch whole. A thinned patch lies behind the whole one in places, so a far curved
  wall kept no fog. `run_drawn`'s `patches_whole` keeps them as the frame has them.
- **A surface seen edge on.** A fixed bias is a number of depth steps; on a steep surface one
  pixel spans many. Dark dots along trims went with a slope-scaled bias (`kOverSlope`).

**The rule:** when one renderer draws over another's depth, feed it the same vertices through
the same matrix, and give the bias a slope term. A fixed bias large enough to hide a geometry
mismatch also lets decals through walls.

**How it was found:** q3tourney5's spire stayed clear in the fog; a switch that drew every
surface whole (no sight, no thinning) fogged it, which named the thinning.

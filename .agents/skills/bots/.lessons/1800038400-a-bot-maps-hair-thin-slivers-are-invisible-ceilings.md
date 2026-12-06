---
title: A built bot map's hair-thin slivers and near-equal planes are invisible ceilings
date: 2026-12-06
scope: games/shooters_edge/q3/server/q3_botmap_space.cpp
concepts: [bot-map, aas-build, botmap, flat-leaf, patch, plane, trace, jump-pad, m83c, se-q3-botmap]
---

- To find where a built bot map routes slower than the shipped one, read `se-q3-botmap`'s item
  route tables (the slowest pairs), then `--path="x y z;x y z"` (add `--path-walks=1` for every
  step) on both maps: the first way the shipped map takes that ours lacks names the place. Then
  `--probe` there (`--probe-faces=1` lists every face of the area).
- An item's area is not the area at its origin: a map may part a room's air from a thin floor
  area under it, and an item falls to the floor. Take the first open area at or above it, then
  trace down to a floor, as the bots' goals do.
- A leaf thinner than a quarter unit (two cuts a hair apart) filled solid everywhere made
  invisible ceilings: q3dm17's middle jump pads threw bots into one at 448. Fill such slivers only
  until the flood from the spawns has sealed the void, then reopen those open on both broad sides
  (stacked ones look through each other), or a sliver in a wall joins the rooms at its ends.
- The bot map trace splits a line 0.125 past each plane, so two parallel planes 0.03 apart hold a
  piece in the impossible region between them, which the tree calls solid. A curve's facets give
  such planes: pool a patch's planes (near-equal is one) and make near-axial ones axial at a
  quarter unit. q3dm17's mean item route went from 9.4 s to 6.4 s (shipped 6.7 s).

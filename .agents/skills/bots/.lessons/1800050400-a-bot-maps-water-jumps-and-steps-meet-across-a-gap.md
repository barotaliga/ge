---
title: A bot map's water jumps and step-downs meet across a gap, not only in one upright plane
date: 2026-12-09
scope: games/shooters_edge/q3/server/q3_botmap_ways.cpp
concepts: [bot-map, aas-build, water-jump, step, bevel, overhang, se-q3-botmap, m83c]
---

- Two floors' rims meet only when they stand in one upright plane. A floor edge that overhangs a
  pool (q3dm12, q3ctf2) or a stair edge bevelled into a short slope (q3dm11) leaves the rims a few
  units apart, so no way was built and whole rooms could not be left.
- Find such a gap with `se-q3-botmap --path` (it prints the start and goal areas on "no route") and
  `--probe --probe-faces`: a sloped solid face (`n0,-89,44 k1`) between two floors is the bevel.
- `item-routes.shipped-only` against the shipped map is the number to drive to 0 per map; rerun
  every map of all three games (`/mnt/project-files/notes/m83c-botmap-sweeps/`) after a change to
  the ways, since a looser rule can open ways elsewhere.
- Raise `kQ3BotMapRecipe` with any change to the ways, or kept bot maps stay as they were.

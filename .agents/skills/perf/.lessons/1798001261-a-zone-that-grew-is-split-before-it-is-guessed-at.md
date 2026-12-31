---
title: A zone that grew is split into temporary zones before its newest file is blamed
date: 2026-12-23
scope: games/shooters_edge/client/figures/figure_boxes.cpp, games/shooters_edge/client/world/world_extras.cpp
concepts: [temporary-zones, figure-box, memo, se-timedemo, same-bytes]
---

- `world.extras` had grown fourfold and the file named after the slime was the suspect. A `GE_ZONE`
  round each call under it and one `se-timedemo --size=320,180 --stride=4` run (40 s) put it on the
  figures' boxes instead, which had been there all along: the slime only made more figures near.
- A release build of one game (`-DSE_GAMES=q2`, target `labs`) is what to time; 13 minutes cold.
- What does not move needs no measuring: a frame-to-frame memo keyed on everything the result reads
  (model, frames and their share, place, angles) is exact, and most things on a map stand still.
- Prove it by running the old function beside the new one over a demo and comparing the bits.

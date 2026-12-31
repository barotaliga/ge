---
title: Try a built bot map on the brain by packing it over the game's paks
date: 2026-12-06
scope: games/shooters_edge/games/q3/labs/se_q3_botmap_lab.cpp
concepts: [bot-map, aas-build, botmap, jump-pad, teleporter, se-q3-brain, se-q3-botmap, m83c]
---

- `se-q3-botmap --pack=.../pak0.pk3 --map=q3dm17 --write-aas=<dir>/maps/q3dm17.aas`, then
  `cd <dir> && zip built.pk3 maps/*.aas`, then `se-q3-brain --pack=.../pak0.pk3
  --files=<dir>/built.pk3 --map=q3dm17`: the last pack in `--files` wins, so the brain loads the
  built file. The bot map's checksum is not checked by the brain.
- A jump pad's push follows the game's aim at its target (height over half gravity gives the
  time, the level distance over that time times 1.1, the up speed time times gravity); foresee
  it again from where it lands while it lands on the same pad.
- A trigger's areas are those its model box reaches grown by the ducked box, whose contents hold
  the pad or teleporter mark the space gave them.

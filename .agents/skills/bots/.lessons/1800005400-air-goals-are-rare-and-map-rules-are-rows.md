---
title: A Quake III bot's air goal is rare on the stock maps; a map's own rules are rows
date: 2026-12-06
scope: games/shooters_edge/games/q3/server/q3_brain_place.cpp
concepts: [q3-brain, air-goal, map-script, crusher-button, se-q3-brain]
---

- A bot goes for air only after six seconds with its eyes under water. In 180 s matches of four
  bots on q3dm2, q3dm12 and q3ctf2 (the stock maps with water) none stayed under that long: the
  `air-goals` metric of `se-q3-brain` reads 0. That does not mean it is broken.
- A map's own rules for its bots (`Q3MapScript`) are rows found by the map's name in any case:
  bobbing platforms never ridden, a crusher set off. The crusher itself is found from the map's
  entities (a shot button, the movers it sends down that hurt, and their team), so a row holds no
  coordinates (the trace audit fails a run of copied numbers). They run from `choose_ways` in every
  mood but fighting. `se-q3-brain --map=q3tourney6 --addbot="sarge 3,xaero 3"` counts the frames
  the button is shot (`crusher-shots`); with the crusher row off, the same match scores differently.

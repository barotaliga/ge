---
title: Judge false ground by 128 units or more; shipped bot maps are honest and still fail a tighter rule
date: 2026-12-23
scope: kits/gen3/bot_walls.cpp, kits/gen3/bot_walls.hpp
concepts: [false-ground, aas, bot-map, slack, sweep]
---

- 32 units over an area's own size named 168 areas of the 36 bot maps Quake III Arena ships, 128 none.
  Sweep a new rule over every shipped map before it may shut anything.
- The bot maps with doors marked as doors are the newer ones in `pak4.pk3`. A lab given `pak0.pk3` alone reads
  older ones and sees no walls: `se-q3-brain --pack=<pak0> --files=<pak1>,<pak2>,...`, one comma list.

---
title: A standalone bot that stands still says why in its feet, so print them before guessing
date: 2026-12-26
scope: bot/rtcw, bot/brain/ctf.cpp, bot/brain/fighter_goto.cpp
concepts: [standstill, no-route, trap, cut, ladder, nav, told]
---

`sebot-rtcw-versus --told=8` prints each bot's job and its pilot's mode and reason. Four standstills looked
the same from outside and had four causes:

- `idle, no route` from the first second: the goal lies in a "trap" (no way on foot back out), which
  `go_to` refuses unless it is the fighter's `objective`. A side that drops out of its rooms into the map
  sees the whole map as one.
- `idle, no route` later on: a jump or ladder missed twice is cut for good; `pilot_forgive` gives it back.
- `walk` against a tree or a fence: a clip brush taken for a ladder. In version 46 maps only a side with the
  ladder surface flag is one.
- `walk` at a low opening: the nav's body is 56 units tall and this game's is 72; it must stoop.

A map's nav is also the first thing to time: huge bounds (mp_assault, 35M cells) cost minutes in any
pass that visits every cell.

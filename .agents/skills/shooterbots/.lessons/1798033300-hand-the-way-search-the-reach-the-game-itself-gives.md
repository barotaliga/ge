---
title: Hand the way search the reach the game itself gives, or a thing two units off costs seconds
date: 2026-12-23
scope: kits/shooterbots/way.cpp
concepts: [reach, items, goal, armour, health, measure]
---

The search feels out places 16 apart, so a goal box a few units smaller than the game's own reach can
fall between two of them. One bot's box ended two units short of where he could stand: the way to
armour beside his path became a climb over crates (13.5 s instead of 1), he gave it up as too far, and
came to the level's boss with 44 health and no armour. With the reach read from the rule that hands
out items (`rtcw_items_reached`: 44 and 36 off, less the half width the search adds itself) he took
it. On twelve runs of three levels deaths fell from 2,406 to 426. When a bot gives up things in plain
sight, print the way's legs with their seconds before touching his patience.

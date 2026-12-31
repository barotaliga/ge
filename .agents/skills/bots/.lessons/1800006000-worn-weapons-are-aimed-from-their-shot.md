---
title: A Quake III bot aims a worn weapon by its shot; one 120 s match cannot tell the change
date: 2026-12-06
scope: games/shooters_edge/games/q3/server/q3_brain.cpp
concepts: [q3-brain, sv-wear, worn-arms, worn-shot, cr-bots, se-q3-brain, hit-share]
---

- With `sv_wear q1|q2` the bot folder's weapon list still describes Quake III Arena's own shots.
  The brain keeps the folder's list and, as each map starts, lays each worn slot's shot over it
  (`q3_worn_shot` in q3_worn_arms.hpp: speed, fall, fuse, hit, blast radius, the numbers the shot
  is fired with). Names stay the slots', so weights, inventory and the brain's rows still match.
- A single `se-q3-brain` match swings by several frags from the seed alone. Judge a brain change
  over `--seed=1..4` at least and read `hit-share` (hits a shot) beside `score`. Run at most four
  debug labs at once: eight ran the container out of memory.
- Still open: the weights pick a worn weapon by the slot's name, so a super nailgun in the
  railgun's slot is still chosen for long shots.

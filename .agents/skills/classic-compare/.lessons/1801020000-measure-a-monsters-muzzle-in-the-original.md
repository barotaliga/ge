---
title: Measure where a monster's shot starts in the original with entity dumps ten a second
date: 2026-12-24
scope: games/shooters_edge/q2/defs/q2_muzzles.hpp, .agents/skills/classic-compare
concepts: [muzzle, monster, agentshot, ents, quake-ii]
---

Quake II's `tools/agentshot.py --fixed --no-notarget --ents 1.5,1.6,...` (30 times at most a run)
catches a bolt in the very frame it is made, before it moves: its origin less the monster's, turned
by the monster's yaw, is the gun's place to a tenth of a unit, and the monster's `frame` says which
of its attacks it was. The same dumps show a blow's frames.

- Stand the player 200 to 450 units before the monster along its own yaw (a first run with
  `--ents-filter monster_` gives both); try several of its kind, many never fire in 3 s.
- `se-q2-monster-fx` films a blow (`berserk`, `mutant`) only with `--film=1`: without it the camera
  can end outside the map. Use the release build, a debug one takes over ten minutes.

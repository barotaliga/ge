---
title: Worn physics: hand the bot library the worn speed only, not the ground and air numbers
date: 2026-12-06
scope: games/shooters_edge/games/q3/server/q3_brain_worn.cpp
concepts: [q3-brain, sv-physics, cr-physics, worn-physics, bot-library-physics, se-q3-brain]
---

- The library's `Q3AasPhysics` (from the `phys_` settings) judges jump run-ups and foresees moves.
  `q3_brain_wear_physics` scales its top speeds by the worn speed after each map's library is made.
- Handing over Quake's friction, acceleration and air numbers as well scored 85 frags against 109
  over eight seeds on q3dm6: the library foresees by the arena's own move rule, and another game's
  numbers under that rule mislead it. Quake's speed is the arena's (320), so `sv_physics q1`
  changes nothing for the bots; Quake II's (300) does.
- Quake II's ground and air numbers on the arena equal the arena's own, so a full hand-over and a
  speed-only one play the same bits there: compare under `sv_physics q1` to see the difference.

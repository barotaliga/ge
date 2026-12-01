---
title: A shot node's sight line must not start inside a solid
date: 2026-12-01
scope: plugins/shooterbots/way_bosses.cpp
concepts: [way-shot-sees, way-shot-triggers, startsolid, shot-node, secret-door, r2m5]
---

- A hull trace that starts inside a solid (a node in a shut door's doorway: the nav leaves doors
  out of its world) comes back `startsolid` with fraction 1 and no entity, so the old check
  `fraction < 1 && ent != e` let it through as a clear line. r2m5's shot trigger *73 was given a
  node inside the shut door t5; he went there eight times in 100 s and never hit it, and ran out of
  time. `way_shot_sees` refuses such a line; r2m5 finishes at 746 s.
- To find which node a step is worked from, print the setup's candidates and their trace flags
  once (a fprintf in the node loop behind an environment variable, a 5 s run): the last line
  printed is the node kept.
- A long map that "runs out of time" may be slow, not stuck: run it once with
  `--map-seconds=1800`. r2m5 finished at 1082 s, which pointed at waste, not a wall.

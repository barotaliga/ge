---
title: A Quake II hit gives its point as both ends, so its way is worked out from who aimed at it
date: 2026-12-23
scope: games/shooters_edge/client/world_fx_strikes.cpp
concepts: [strike, shot-from, sparks, temp-entity, direction, quake2]
---

The reader of Quake II's messages sets `e.at = e.end` for a hit. An effect that took `e.end` for the
shot's start got a line of no length, and `engine_dir` of nothing is straight up: every spark in the
game rose like a fountain. Before trusting an effect's own line, check that it has a length. What
showed it was a film of the gun at a wall (`se-client --fire-film --fire-frames=1`), not the
recorded matches, where the hits are far away.

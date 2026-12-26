---
title: Holding backward into the teleporter just left is a trick players want, and single player blocks it
date: 2026-12-26
scope: games/shooters_edge/q1/server, genres/shooter/client.cpp
concepts: [teleport, telefrag, deathmatch, player-move, hold-back]
---

A QuakeWorld player backs into the teleporter he came out of to telefrag his follower. A rule that
holds him back breaks play, however fair it looks.

- "It does not work" on a deathmatch map is most often `map dm3` typed with `deathmatch 0` (the start without nQuake): that is
  Quake's single player on the original move, which ignores backward for 0.7 s after a teleport.
  Ask for, or read, `deathmatch` before changing the arena move.
- `se-teleport` with a real map counts the times through on both moves.

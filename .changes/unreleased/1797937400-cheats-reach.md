---
type: Fixed
title: A server hands its sv_cheats to the game
---

A dedicated server's `+set sv_cheats 1` was kept by the console and never reached the game: `ServerConfig::cheats` carries it, at the start and when it moves.

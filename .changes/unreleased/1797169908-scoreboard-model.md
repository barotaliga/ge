---
type: Added
title: A scoreboard model any game can draw
---

`ge::hud::Scoreboard` (`engine/hud/scoreboard.hpp`) holds a match board's rows and orders them the same way for every game: by score, equal scores in slot order, spectators ranked at -999; it totals the teams (score, players, lowest, mean and highest ping), orders them, marks the local player's team, and keeps the board's compact spacing once it has gone compact. Each game still draws its own board.

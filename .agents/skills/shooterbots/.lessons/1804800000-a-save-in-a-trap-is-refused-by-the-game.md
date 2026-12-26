---
title: A save inside a trap is refused by the game, not outlasted by the run
date: 2026-12-26
scope: games/shooters_edge/labs/solo_game.hpp, engine/play/level_run.hpp
concepts: [campaign-play, level-run, saves, trap, stuck, go-back, returns]
---

- A run that goes back to its newest save goes back into the trap the save was made in (a pit that floods, an
  island with no way off). The run cannot tell a lost fight from a trap; the game can: no foe was about.
- `LevelGame::go_back` answering false makes the run take the save before. Refuse after two such deaths, or
  the second time he is stuck from it; never the first save, or nothing is left to go back to.
- When the runner's numbers alone broke one level of 32, the fix that ended it broke another by chance (a
  leap to an island at one seed). Run all levels at three seeds after every change of the saves' rules, then
  six more seeds before believing it.

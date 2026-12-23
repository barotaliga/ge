---
title: The shared client reads a game's bits through its module row, not its defs
date: 2026-12-22
scope: games/shooters_edge/client
concepts: [se-games, one-game-build, client-module, effects-missile, q2-look, se-alone]
---
`-DSE_GAMES=q1` builds the shared client without `q2/defs/*.cpp`: a new call to a `q2_` function in
`games/shooters_edge/client/` compiles and fails to link there, in the merge queue only. Ask the
row (`client_module("q2")`, null when left out; `effects_missile` and its like) instead.

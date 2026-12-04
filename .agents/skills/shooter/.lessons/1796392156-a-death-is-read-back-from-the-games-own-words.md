---
title: A client learns who killed whom by matching the printed line against the game's own death-line templates, so it works on any server and recording
date: 2026-12-04
scope: genres/shooter/obituaries.hpp, games/shooters_edge/client/hud_overlays.cpp, games/shooters_edge/q2/client/q2_module.cpp
concepts: [obituary, frag-feed, templates, words, any-server]
---

The classic protocols print a death as a sentence; there is no event. `ObituaryBook` takes the
game's templates (`%1` victim, `%2` killer; Quake's are `profiles::kQ1ServerWords`' `obit_*`,
`tk_*`, `self_*`, `world_*` rows, whose key also names the weapon) and reads a line back. Rows are
tried longest fixed text first, and a fit whose names are on the roster wins, so "A's B" names
parse right. A game with a function that says its death lines instead of a table (Quake II's
`sq_obituary`) makes its templates by calling it with `%1` and `%2` as the names for every weapon,
cause, way of landing and gender, and dropping repeats (`ClientModule::obituaries`). The teammate
table is carried the same server-neutral way: a stuffed `//tinfo` comment line, eight fields any
QuakeWorld match server sends, four more of ours after them.

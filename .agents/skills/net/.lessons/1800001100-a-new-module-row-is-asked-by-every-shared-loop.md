---
title: A game's new row in a module table must answer every call, and the server's console needs a terminal
date: 2026-12-03
scope: games/shooters_edge/net/net_module.hpp, games/shooters_edge/games/q3/net/q3_module.cpp, engine/server/main.cpp
concepts: [net-module, module-row, required-calls, remote-stubs, dedicated-console, pty, script, fs-basegame]
---

`fs_basegame <id>` finds a game's dedicated server only through its row in the network's module
table, and the shared window code calls most of a row's functions for EVERY module with no null
check (`remote_commands`, `remote_teleporters`, `remote_world`, `remote_frame`, `remote_new`).
A game that only has its server yet still fills the whole row: each call it cannot do returns
empty, and the join says in a player's words that it is not there (`remote_step` returns
`dropped` with `Remote::why`). A test walks the row.

The dedicated process reads its console only when stdin is a terminal it owns, so a pipe types
nothing. To drive it in a script, give it one: `(sleep 5; printf 'map q3dm6\r') | script -qfc
"build/debug/sesv ..." /dev/null`, lines ended with `\r`.

A rule a `ServerGame` lists (`ServerGame::rules`) becomes the core's own cvar and is read once,
at `create`. Settings that must change while the game runs stay the game's: leave them out of
the list, read `ServerConfig::created` at `create` for a `set` made before it, and take them by
name in `ServerGame::console`.

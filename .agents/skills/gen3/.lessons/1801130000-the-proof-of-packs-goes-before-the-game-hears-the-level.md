---
title: The proof of a window's packs is sent before the game hears of the level
date: 2026-12-22
scope: games/shooters_edge/net/gen3_remote.hpp
concepts: [pure-server, packs, remote, mount-program, two-programs, level-told]
---

The client end answers a server that checks packs while it reads the game state, out of
`ClientConfig::packs`, before the `game_state` event reaches the window. A change of the window's
packs made as the level is told is therefore too late for that server: it must stand before the
state comes. `gen3_remote_step` asks for the join's program first thing for that reason, and
`hold_packs` follows any change. Neither may be done as the join starts: a console line starts it,
which the window's own menu may be running, and the mount builds that menu again.

---
title: Try the hub's Watch against a server that checks files, one server a game
date: 2026-12-30
scope: games/shooters_edge/hub, games/shooters_edge/net/gen3_tv_relay_impl.hpp
concepts: [hub, watch, setv, sv-pure, packs, local-trial, web-build]
---

The TV tests watch a server whose packs hold no client program, so nobody is checked there. A real
Quake III Arena server (sesv on the game's own paks too) lets a spectator in only with the proof of its
packs, and `setv --watch` was put out every five seconds. One debug `sesv` a game beside a debug
`sehub --content=local`, then `/relay/<host:port>` and the hub's log, shows it in half a minute.

For the page itself build only the viewers: `cmake --build build/web --target
shooters_edge_viewer shooters_edge_play shooters_edge_viewer_moon` (1443 steps against 3855 for
`make build:web`).

And look at the page of EVERY game, not only at the TV node: Quake II's broadcast played natively
(`tv_watch_frame` and `watch_live_step` against the node) while the page stopped at "Starting" for ever,
since a line for the browser's build alone (`#if defined(__EMSCRIPTEN__)`) left out that game's reader of
packed recordings. No test builds the page's viewer, so a line only the browser's build has is
seen by nobody until a page is opened.

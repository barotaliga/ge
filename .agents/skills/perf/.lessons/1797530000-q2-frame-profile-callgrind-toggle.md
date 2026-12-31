---
title: Profile a classic game's frame alone with callgrind's toggle on the listen frame
date: 2026-12-11
scope: games/shooters_edge/games/q2/server, games/shooters_edge/games/q1/net, games/shooters_edge/labs/se_q2_map_sweep_lab.cpp
concepts: [callgrind, toggle-collect, listen-frame, map-sweep, monster-touch, native-ents, search-path-copy, m98e]
---

A map sweep's wall time is mostly map starts, so a sampler over the whole run hides the frame.
`valgrind --tool=callgrind --toggle-collect='shooters_edge::client::listen_frame*'` over
`labs se-q2-map-sweep --maps=base1,base3,city2,mine3` counts the frame alone in about 10 minutes;
gdb stack sampling of the whole run (every 0.1 s) is what found the start's cost: the listen
server copied the window's whole search path (the packs' bytes, ~190 MB for Quake II) at every
map. The sweep's digest hashes only its built-in hall, so on the real packs compare the report's
tables, the co-op sweep's pictures (`cmp`), and for a candidate list a temporary build that aborts
when an entity of a listed class is missing from it. Classes set at spawn and kept (a trigger is
never renamed) can be listed once a frame; flags like `box`, `pad`, `solid` are written in dozens
of places and cannot.

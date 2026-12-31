---
title: Shooter's Edge's net/ library globs only qw_, q2_ and q1_ files; a new file needs the prefix
date: 2026-11-22
scope: games/shooters_edge/CMakeLists.txt, games/shooters_edge/net/
concepts: [cmake, glob, undefined-symbol, source-prefix, net]
---

`shooters_edge_classic` builds `games/q1/net/qw_*.cpp`, `net/q2_*.cpp` and `games/q1/net/q1_*.cpp` (and two named
files), not every file in `net/`: a new `net/remote_macros.cpp` compiled into nothing and the test
failed to link with "undefined symbol". A shared file of the window's join goes in `net/` and in
the `SHOOTERS_EDGE_NET_SHARED` list on purpose (M73d3 moved `remote_macros.cpp` there); a game's own
file goes in its module's folder with its prefix.

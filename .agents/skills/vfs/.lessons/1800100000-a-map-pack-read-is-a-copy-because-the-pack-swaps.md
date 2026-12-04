---
title: A file read out of the open map pack is copied into the caller's store, because the next map's pack takes its place
date: 2026-12-04
scope: games/shooters_edge/classic/content/files.cpp, engine/vfs/map_pack.hpp
concepts: [map-pack, find-file, view, lifetime, peek-file, open-pack]
---

The classic search path keeps ONE map pack open and swaps it when another map's file is asked
for, so `find_file` never hands a view into it: the bytes go into `store`. A view into a mounted
archive stays valid for the path's life; one into the map pack would dangle after the next map
loads. A look at a map that is not being played (a list of titles, `map_info`) goes through
`peek_file`, or it would swap the pack the running map still reads its sounds from. The header
edit (`files.hpp` is included by most of Shooter's Edge) rebuilds some 3000 objects: make it
before the session's first build, not during it.

---
title: A game of two programs has two search paths
date: 2026-12-22
scope: games/shooters_edge/classicenhance/pipeline.cpp
concepts: [two-programs, second-search-path, multiplayer-packs, missing-maps, unmounted-packs]
---

A stage run with `--maps=<a multiplayer map>` that reports no error and writes nothing has not looked in the packs that map is in: the load order leaves the other program's packs unmounted. List through `held_by`, and read each name from the search path it came with.

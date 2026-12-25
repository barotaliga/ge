---
title: One game's lab in release without the whole tree: compile its objects off compile_commands.json
date: 2026-12-25
scope: engine/lab, CMakeLists.txt
concepts: [release, labs, ninja, order-only, compile-commands, fresh-container]
---

A long replay needs an optimised lab, and `ninja labs` in a new release directory is 4,500 objects.
Naming a few of its objects is no help: they wait (order-only) for every library the program links.
Configure `-DSE_GAMES=<id>`, build only the static libraries the lab's sources use, run the lab
objects' own lines from `compile_commands.json`, and link them with the libraries that exist inside
`-Wl,--start-group`. That was 1,700 objects in place of 4,500.

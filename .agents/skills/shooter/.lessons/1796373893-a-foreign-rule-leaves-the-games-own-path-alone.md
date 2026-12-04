---
title: A rule another game's weapon brings is a second path beside the game's own trace, held to it by a test, never a rewrite of it
date: 2026-12-04
scope: genres/shooter/hit_rules.hpp, games/shooters_edge/q2/server, games/shooters_edge/q3/server
concepts: [hit-set, hit-rules, direct-hit, shot-meets, remix, bit-exact, digest, disk]
---

A direct hit's half of the hit set (`shot_box`, `shot_meets`) is asked only when a weapon's set
is not the game's own: Quake II's `shoot_line` reads `Q2Server::line_hits` (set by a
`FightHitScope`, null for the game's own) and Quake III Arena's `q3_shot_trace` returns its own
`q3_trace` for its own set. So no recorded match or digest moved, and the set is still held to
each game's trace by a test that runs both over a fan of lines (hits and misses counted, so a fan
that never misses fails). A fan of lines that all cross near the box's middle never misses: make
the lines near parallel and wider than the box.

In a cloud container the debug tree is about 28 GB and the disk allowance runs out near the end
of a full build (the linker dies with a bus error, the compiler with "No space left"). Delete
`build/debug/tests/*_test` and build the targets you need by name
(`cmake --build build/debug --target <test> labs`), and run a lab as `build/debug/labs <id>`:
`make lab` builds everything first.

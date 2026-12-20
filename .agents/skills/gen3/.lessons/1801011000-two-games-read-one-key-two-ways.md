---
title: Two games on the kit read one map key two ways; the seam is a switch, not a copy
date: 2026-12-20
scope: kits/gen3/spawn_text.hpp
concepts: [spawn, spawn-vars, key-case, drop-keys, field-table, lift]
---

The entity text reader looked identical in both games, but two rules differ and both hide in small
helpers: the key helpers a class calls match names case-ignored in one game and case-kept in the
other (while both field tables ignore case and keep a repeated key's last value), and the
single-player type reads `notfree` too in one game and `notsingle` alone in the other. The kit
takes a `KeyCase` and a `SpawnDrops` record for these; a game's own drop key or game-type list
stays the game's. Ask the reader which match each helper uses before lifting a reader: first or
last, case or not, and which keys each game type reads.

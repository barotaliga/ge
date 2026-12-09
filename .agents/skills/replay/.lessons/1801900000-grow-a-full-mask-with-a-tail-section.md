---
title: Grow a chunk whose mask is full with an optional section at its end, not a wider mask
date: 2026-12-06
scope: engine/replay/commands.hpp, engine/replay/commands.cpp
concepts: [commands-track, weapons-section, format-growth, backward-compatible, chunk]
---

The commands track's per-command mask byte had all eight bits in use when the weapon in hand and
the weapon fired were added. Widening the mask would have changed every command's bytes and broken
every recording already written. Instead the new fields ride in a section after the chunk's
commands, present only when some command has one: a reader that reaches the chunk's end has no
section, so old chunks read unchanged, a game that fills nothing writes the very bytes it did
before (no lab digest moves but the one that fills them), and a stray byte after the section is
refused as damage. A carried-over field set in the section must be carried in run order after the
section is read: the commands parsed first still hold each player's value from before the chunk.

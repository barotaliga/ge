---
title: How far a game's loops carry is one row in its adapter; a loop is silent unless its entity is present
date: 2026-12-24
scope: games/shooters_edge/classic/loop_law.hpp, games/shooters_edge/client/demos/demo_sound.cpp
concepts: [loop, loop-law, fall-off, reach, speaker, present, merged-loops]
---

`GameAdapter::loops` (a `LoopLaw`) makes `DemoSounds` sum every copy of a recording and play one voice at the
summed loudness; a game that states none gets the static sounds' fall-off, gone at 333 units. The playback
skips an entity whose `present` is false, so a reader that leaves a map's speakers out because nothing is
drawn of them silences every torch, and no test complains: check one in the reader's own test.

---
title: An effect a scene marks fresh is listed in more than one picture, so what it starts is keyed by its birth
date: 2026-12-04
scope: games/shooters_edge/games/q3/client/q3_effect_meshes.cpp
concepts: [fresh, born-ms, begin-once, between-snapshots, glide, mark, gibs, plum, pellet, held-still, lint, precheck]
---

- **"Fresh" is a property of the snapshot, never of the picture.** A scene made from a snapshot
  marks an effect fresh, and every picture drawn from that snapshot sees the mark: one at the
  snapshot's rate, three or more once the scene glides between snapshots, any number while a
  demo is held still. Guarding "start it once" by the scene's clock (`time_ms` equal to the last
  frame's) held only for the held demo. What a drawer starts on its own (a mark stamped, pieces
  thrown, a score kept, a pellet's burst) is keyed by the effect itself: kind, owner, place and
  `born_ms`, begun when the picture before did not list it fresh (`Q3EffectMeshes::begins`,
  `tests/shooters_edge_q3_effect_meshes_test.cpp`,
  `a_fresh_effect_listed_in_several_pictures_begins_once`). A picture's moment may be BEFORE an
  effect's `born_ms` (the newest snapshot is ahead of the drawn clock), so nothing is dropped
  for being "born in the future" by that key, and a material's clock starts at
  `min(born_ms, now)`.
- **Run the whole precheck before stacking a second piece on a first.** Lint (clang-tidy over
  the changed files) is part of precheck and not of the test runs: three findings in files
  written two pieces earlier (a pointer the analyser could see null, an integer division in a
  float) surfaced only when the full gate ran.

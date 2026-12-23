---
title: A moving lamp's shadow is kept per tile until the lamp has moved enough to show; time it moving, not standing
date: 2026-12-23
scope: engine/render/relight_guests.cpp, engine/render/relight_guests.wgsl, engine/relight/body.cpp
concepts: [relight, guest, stale, trace, cache, benchmark, moving-light, body-memory]
---

A cache of shadows makes a still scene free, so a benchmark whose guests stand still measures
nothing: move a guest a rocket's step each frame, and count the jobs beside the time. The bound that
holds is the move as a share of the distance to the tile (2 %), not a length: far walls then wait
for many frames and the near ones, where the edge moves, do not.

- Rendering tests that read a live bounce need twice the frames since it goes round in two: settle
  32, not 16, or the picture is a little dark and looks like a lighting bug.
- A `sin`/`cos` a sample costs more than the sample on every adapter: turn a constant table once.

---
title: A drawer lent into another game's level meets a map without brushes, normals or solids
date: 2026-12-25
scope: games/shooters_edge/rtcw/client/gpu_rtcw_lent_fx.cpp, games/shooters_edge/rtcw/client/rtcw_tracer.hpp, games/shooters_edge/rtcw/client/rtcw_mark.cpp
concepts: [cr-items, lent-things, version-29, brush-trace, bullet-hole, face-normal, light-grid]
---

A third-family game's effects ask the level three things that a Quake map answers with nothing,
silently:

- `BrushTracer` over a version 29 map meets no brush: every line runs its whole length and every
  place is open. Lines go through the tree of leaves instead (`RtcwTracer`).
- `Surface::normal` is stored by the 46 family's polygons only; on Quake's faces it is zero, so a
  mark cut "facing it" cuts no piece. Take it off the first triangle.
- A missile known only by `Placed` has no path: its way is where it was last frame, and in its
  first frame its angles (whose pitch is positive up in Quake's rules).

Look in a lit place, or with `r_fullbright 1`: dm3's start is so dark that a hole that is there
and one that is missing look the same.

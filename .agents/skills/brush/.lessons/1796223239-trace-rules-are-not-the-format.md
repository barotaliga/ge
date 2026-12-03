---
title: A change to the brush trace is held to both rules on both formats, and to the original by the parity script
date: 2026-12-02
scope: genres/brush/trace.cpp, genres/brush/trace_q3.cpp, genres/brush/crossing.hpp, genres/brush/patch_clip.hpp, genres/brush/patch_solid.cpp
concepts: [trace, trace-rules, q2, q3, patch, facet, golden, parity, remix]
---

How a move is clipped (`TraceRules`) is the tracer's, set by the physics a match plays; the map's
family decides only what it stores (a 46 brush model has no tree, its leaves no contents, only it
has patches). So one edit to a shared part (`crossing.hpp`, `leaf_brushes`, `patch_clip.hpp`) moves
four answers: each rules on each family. `tests/brush_trace_q3_test.cpp` writes the same world
as 38 and as 46 and holds both rules to the same bits on both; run it and `brush_trace_test`
together (`make test T='brush_trace|brush_patch'`), and rewrite `tests/golden/brush_trace_q3.txt`
(`GE_GOLDEN_WRITE=1`) only for a change of behaviour you mean. Quake II's golden
(`brush_trace.txt`) must not move for a change made for 46.

While porting lasts, `porting/parity/q3-collision/run.sh <checkout> 300000 <maps...>` asks the
original game's collision and ours the same questions on the player's own maps and compares the
bits; it needs `brush` built and takes about 5 minutes for 35 maps on the debug preset. A point
trace that runs exactly along a seam between two facets passes through (the comparisons are
strict on both sides): a test that aims a line at a patch keeps off its seams.

---
title: A bounce solved on the CPU and carried on by the GPU must both be converged, or every lit room jumps
date: 2026-12-22
scope: engine/relight/solve.cpp, engine/render/relight_bounce.wgsl
concepts: [relight, bounce, convergence, test]
---

The CPU solves the still bounce at load and the GPU solves the DIFFERENCE as lamps change. Six CPU
rounds against the GPU's converged answer left 8.6 % between them in a closed pale room, seen as a
step in brightness on the first flicker. Twelve rounds are under 1 %.
`tests/render_relight_test.cpp` holds the two together: turn a lamp off on the GPU and compare with a
field built without it. A paler room than the test's needs more rounds, never a looser test.

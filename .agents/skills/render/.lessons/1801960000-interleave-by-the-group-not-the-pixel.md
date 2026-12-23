---
title: Working out one froxel in four saves nothing unless a whole group rests together
date: 2026-12-23
scope: engine/render/living_fog.wgsl
concepts: [compute, interleave, temporal, divergence, froxel, perf]
---

`airfog.light` first skipped three froxels in four with an early return chosen by the froxel's own
place. The pass took 82 ms of the 94 it took before: lanes run together, so a group costs what its
busiest lane costs. Dispatching a quarter of the groups, each lane looping over a square of four and
doing its due one FIRST, took 27 ms. A jitter sequence indexed by the frame number is biased when a
froxel's turn comes every fourth frame (base 2 repeats every four): index it by the turn, frame / 4.

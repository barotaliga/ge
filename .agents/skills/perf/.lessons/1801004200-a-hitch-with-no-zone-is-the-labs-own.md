---
title: A slow frame with no zone and no GPU span past its usual is the lab's own work
date: 2026-12-22
scope: games/shooters_edge/labs/gpu_se_timedemo_lab.cpp
concepts: [timedemo, hitch, slow-frames, pictures, read-back, before-after]
---

`se-timedemo`'s slow-frames table showed one 32 ms frame in every run, at every quality and on both
clocks, with "-" for its zones: the frame whose picture the lab reads back. A hitch that never moves
and names nothing is the bench's own; leave such a frame untimed (`bench.skip`). Numbers taken with
`--clock=wall` (all before 2026-12-22) do not compare with the demo clock's: a fast run on the wall
clock keeps seconds of old smoke on screen.

---
title: Time a stage beside a game with a small program over EnhanceJob
scope: games/shooters_edge/classicenhance/progress.hpp
concepts: [enhance-job, side-work, cancel, give-up, rebake, frames, measure]
date: 2026-12-27
---
No lab rebakes a map through classic enhance. To time a stage, a cancel or the frames beside it, link
a 40-line program to the `classicenhance` tool's libraries (`ninja -t commands classicenhance` gives
both command lines): `EnhanceJob::start_at` with `only` and `maps`, a thread that works 5 ms sixty
times a second and counts its late frames, `cancel()` after a few seconds. DM1's light takes 10 s on
four cores and E1M1's 22, and the cache's `.gerb` files must be the same bytes before and after.
A bake given up returns no luxels: whoever calls `bake_scene` looks at `stopped` before the size.

---
title: A compute pass costs its slowest lane, so give each ray its own lane
date: 2026-12-23
scope: engine/render/living_fog_guests.wgsl
concepts: [compute, rays, lanes, dispatch, apple]
---

The fog's guests pass traced up to 45 rays one after another in one invocation (a cell, its guests,
three rays each). Cutting how many cells asked from thousands to 150 changed nothing on the M3 Max
(0.16 to 0.18 ms; 1.56 ms with 14 rockets, 0.08 and 0.09 with a lane a ray), while the software adapter showed half: there the work
adds up, on a GPU the longest chain sets the time. Before asking less often, look at the longest
serial chain a lane runs; make the dispatch one ray a lane and gather the answers as bits with
`atomicOr` / `atomicAnd`.

---
title: One not-a-number ray visits the whole tree and holds the frame; test it by the nodes visited
date: 2026-12-24
scope: engine/render/wgsl/trace.wgsl, engine/render/ao_trace.wgsl, engine/render/ao.wgsl
concepts: [ray-tracing, bvh, nan, ambient-occlusion, normal, depth, slow-frame]
---

A normal rebuilt from the depth is not a number where both neighbours of a pair are empty. `min` and
`max` drop such a number, so every box test passes and the ray looks into every node; the answer is
still "no hit", so no picture shows it, only a pass a hundred times slower. `probe_trace` counts the
nodes a ray visits (`TraceProbeHit::visits`): hold a new kind of ray to that. Test for such a number by its
bits, since a compiler with fast maths may drop `x != x`.

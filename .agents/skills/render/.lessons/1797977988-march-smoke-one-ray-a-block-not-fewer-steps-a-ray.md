---
title: Make volumetric smoke cheaper by one ray a block of pixels; fewer steps on some rays blotches it
date: 2026-12-22
scope: engine/render/explosions.cpp, engine/render/explosions.wgsl, engine/render/explosions_up.wgsl
concepts: [explosion, smoke, raymarch, half-resolution, upsample, performance]
---

Varying the step by how dense or how far each ray ran left patches in the smoke (45 dB against the
full march) and saved nothing measurable. Marching one ray for a 2x2, 3x3 or 4x4 block chosen by
how much screen the blasts cover, writing the depth each ray stopped at, and filling in by that
depth costs about a third and stays at 57 to 59 dB. On the software adapter compare wall time of
whole frames less an empty frame: its GPU timestamps for these passes are noise.

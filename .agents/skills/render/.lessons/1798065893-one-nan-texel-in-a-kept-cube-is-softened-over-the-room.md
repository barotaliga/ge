---
title: One texel that is no number in a kept cube shows as black specks, and as a black room once softened
date: 2026-12-23
scope: engine/render/room_probe_keep.wgsl, engine/render/glass.wgsl
concepts: [nan, room-probe, cube, soften, black-specks]
---

A stained window had a handful of black pixels at some angles only. The world drew without a fault, but
one texel of the kept cube held a NaN, and the soften pass had spread it over whole levels, so every
diffuse look that way was NaN too. To find which term it is, paint each term's `!(x >= 0.0)` in its own
colour at the end of the fragment shader. A pass that keeps a picture for later looks drops such texels
where they enter (`select(vec3f(0.0), min(c, vec3f(6e4)), c >= vec3f(0.0))`), not where they are read.

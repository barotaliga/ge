---
title: A term that is a share of the frame's white is a lamp in a dark room
date: 2026-12-30
scope: engine/render/slime.wgsl, engine/render/slime_air.wgsl, engine/render/wgsl/slime_read.wgsl
concepts: [slime, glow, white, dark-room, unlit, hall, exposure]
---

`white * 0.24` looks right in the lit pit it was tuned in and reads as unlit paint in a dark hall: the
white is the eye's, not the room's. Scale such a term by how lit the surface is (`slime_glows`), and look
at the liquid under a roof at three levels of room light with the eye held (`gpu-slime`'s `hall`).
A lamp whose strength is meant for a softened fall-off must hand its core along (`GlassLamp::core`): with
a bare 1/d^2 it is hundreds of times too strong a hand's breadth away.

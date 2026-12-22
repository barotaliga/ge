---
title: A left hand's picture is the right one's flipped only when both draws get the SAME Lighting
date: 2026-12-22
scope: engine/render/viewmodel.wgsl
concepts: [viewmodel, mirror, left-hand, lighting, normal-map, include, shader-feature]
---

`HeldDraw::light` is in the gun's own frame, which a mirrored placement flips. A game passes
`mirror_lighting`'s so the lamp stays where it is in the world, and the picture is then rightly NOT
the right hand's flipped. To test the mirror (a normal map's frame, the culling), give both draws
one unmirrored `Lighting` and compare with the picture flipped: they agree to 0.01 levels.

An `#include` cannot stand inside a shader's `#if`: include the library always; what an entry point
does not reach is pruned.

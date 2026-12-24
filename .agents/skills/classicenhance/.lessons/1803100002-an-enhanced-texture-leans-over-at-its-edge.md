---
title: An enhanced texture's outermost texels belong to its far side; a model's skin holds them back
date: 2026-12-24
scope: games/shooters_edge/app/classic_models.cpp
concepts: [seam, atlas, padding, normal, repeat, item-box, bright-line]
---

The grower makes a texture for a wall that repeats it: the outermost rows of the colour and the
normal lean toward the other side. On a face that ends there (a box's side) a lamp shows them as a
line. So a skin sheet holds each face's picture from half a pack's texel in, and keeps a rim round
the whole sheet as well as gaps between faces, since the material's sampler repeats. To find whose
line it is, take the same picture with `r_models_upscale 0`: `r_relief 0` changes the walls too.

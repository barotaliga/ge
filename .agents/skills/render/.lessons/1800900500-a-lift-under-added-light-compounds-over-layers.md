---
title: A lift under added light compounds over layers, so its gain stays low
date: 2026-12-04
scope: genres/brush/app/material_scene.hpp, genres/brush/app/material.wgsl
concepts: [modern-look, additive-over-lit-wall, over-parts, lift, gain, stacked-layers, float-target]
---

Adding display values comes to more light than adding the two lights, by a share that grows
with what was there. A frame that keeps light can take that share back without reading itself:
one draw that multiplies what is there (source factor the destination's colour, destination
one) before the light is added; a float target does not clamp the factor. Fitted over one
layer the gain is about 5, but every layer over another lifts what the ones before left and
nothing clamps at white: a lightning beam's stacked layers burned out. Try a gain on a frame
with stacked additive layers (beams, balls), not only on one burst; 2 held.

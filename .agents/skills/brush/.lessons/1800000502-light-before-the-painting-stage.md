---
title: A material's light added BEFORE the stage that paints it is lost by a face read from the painting stage on
date: 2026-12-03
scope: genres/brush/material_face.cpp
concepts: [material-face, light_under, light_stages, cutout, window, additive, stage-order, played-over]
---

`material_face` reads a material as one picture: the first stage that paints the surface is the
face, and the stages after it that add light are `light_stages`, played over the frame. A
material may add its light FIRST and paint a cutout over it: a teleporter's swirl in two added
stages, then two alpha-tested turning rings, then the lightmap at equal depth. Read from the
painting stage on, the face was the rings' picture (still, where the classic picture turns
them) and the swirl was in neither the face nor the stages played: the teleporter showed as
two dark arcs in the void. The scan of the stock scripts found the same shape in a floor grate
over a scrolling glow, a glass frame, a target and a coil.

**The rule:** the stage ORDER is part of what a material shows. A light added before a face
with holes (a cutout, a window) lies under the face, in its holes: no one picture holds it, and
playing it after the frame would lay it over the face instead. `light_under` marks such a face;
a renderer that plays stages plays the material whole and leaves the face out
(`stages_played_over`, `material_pictures(..., light_played)`). Under a solid face the light
is covered, and nothing is lost.

**How it was found:** the side-by-side pictures of all the stock maps, not a number: the view's
mean level was within 4% of the classic picture's, because two small rings are few pixels.
Look at every pair once; a mean hides a missing effect.

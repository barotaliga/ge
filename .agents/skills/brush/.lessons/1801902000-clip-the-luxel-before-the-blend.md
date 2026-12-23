---
title: A band half a luxel wide along a face's edge is the light clipped after the blend
date: 2026-12-23
scope: kits/brush/app/
concepts: [lightmap, gl-look, overbright, clamp, bilinear, band, debug-view, map-tour]
---

Quake's 3D-card look differed in a strip along floor and wall edges while the software look matched
there, which looked like a lightmap placed wrongly. The original clips each luxel at white when it
makes the lightmap, and the card blends the clipped ones; ours blended first. It shows only where a
dark luxel lies beside one past white. The original's `r_lightmap 1` (light alone, inverted there)
showed it in one picture: try a renderer's own debug views before guessing at offsets. The same
goes for anything a renderer worked out per vertex, per span or per upload: find WHERE it was
sampled first (sky corners every 128 units, sky spans of 32 pixels, stretched textures).

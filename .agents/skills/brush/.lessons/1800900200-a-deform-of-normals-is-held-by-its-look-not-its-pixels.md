---
title: A deform that only leans normals is held by its look, not by its pixels
date: 2026-12-04
scope: genres/brush/app/material.wgsl, genres/brush/app/material_scene.cpp
concepts: [deform-normals, drift, value-noise, environment-map, facets, pixel-share-unmoved, staged-things-in-a-scored-view]
---

The noise that leans a material's normals is our own, so a flag's facets fall where ours fall and
the share of pixels within 4 levels of the original does not move (98.81% to 98.79%): judge it by
the crop beside the original's (smooth shine before, facets after), and say so on the row. The
deforms run in order in the vertex shader and hand on both the place and the normal, since a wave
after a lean moves along the leaned normal. Scoring a view against the original with the lab's
staged things on (`--things=1`) reads as a collapse (63%): the things are not in the original's
frame.

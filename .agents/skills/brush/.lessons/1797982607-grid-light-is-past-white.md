---
title: The light grid's light is several times white, so hold it before a highlight reads it
date: 2026-12-22
scope: kits/brush/app/material_surface.wgsl
concepts: [grid-light, highlight, ggx, overbright, blown-out, display-value]
---

A grid's one-sided light is a display value that the classic picture stops at white and then brightens
twice, so it reads 2 to 3 where a lamp stands, and as light (the sRGB curve) that is 5 to 12: a
highlight of it bleaches the whole mesh in the light's hue. Hold it at white with its hue kept
(`held_light`) before the shine; the diffuse sum is held after it, as the vertices are.

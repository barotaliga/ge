---
title: Glow reads as heat only when dimmer also means redder
date: 2026-12-22
scope: engine/render/lava.wgsl, engine/water/glow.cpp
concepts: [lava, blackbody, tint, from-below, goo, salmon, muddy]
---

A hot surface's dark parts must come from a lower temperature read off the glow table, never from the
bright colour times a factor or mixed toward a rock's grey: scaled orange turns to salmon and brown mud,
most of all in a fog (the view from inside lava). Pick the fog's bands so the red carries farthest, tint
it at a luminance of 1, and lay darkness on as kelvin.

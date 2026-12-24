---
type: Fixed
title: A window's mirror no longer smears behind pillars or tears the sky
---

A mirrored ray that passes behind a thing the kept room's stand sees in front of it (`wall_along` in `engine/render/glass.wgsl`) is followed until it comes out, instead of taking the thing's colour in ripples, and one that never comes out shows what is seen round the thing. The search no longer gives up half way or steps over a wall beside open sky, which tore the mirrored sky into stripes.

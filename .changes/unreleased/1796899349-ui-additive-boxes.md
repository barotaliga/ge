---
type: Added
title: Additive 2D boxes
---

`ui::Box` takes a `blend`: `Blend::over` (the default) lays it over what is there, `Blend::add` adds its colour, times its coverage and opacity, and keeps the target's alpha, so a glow or a scrolling sheen brightens the HUD numbers under it instead of painting them out. The CPU raster and the GPU 2D pass draw it alike.

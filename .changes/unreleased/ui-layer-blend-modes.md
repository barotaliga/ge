---
type: Added
title: The 2D layer's boxes blend as layers (multiply, screen, modulate2x, darken and more) and tile their images
---

A box in a menu or HUD can now be multiplied, screened, modulated, darkened, added without its alpha, laid over premultiplied or replaced, beside laying it over and adding it (`ui::Blend`), exactly at soft edges on the CPU raster and the GPU's 2D pass alike; `ui::blend_from_factors` names the mode a classic source and destination blend-factor pair is. A box's image can repeat past its edges (`Box::tile`), so a scan-line sheet a few pixels tall covers a screen and scrolls.

---
type: Added
title: The crosshair's gap, thickness and outline, and a code to share it
---

`crosshair_gap`, `crosshair_thickness` and `crosshair_outline` shape the ten crosshair styles in every
game. `hud/crosshair_code.hpp` writes the whole crosshair (style, colour, size, opacity, gap, thickness
and outline) as a short code such as `CH-2903Z-T08F8-271J6-8353G` and puts one on, refusing a wrong
code in plain words. A game's own crosshair picture stays as it is.

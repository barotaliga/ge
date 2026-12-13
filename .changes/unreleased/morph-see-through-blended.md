---
type: Fixed
title: See-through models can be blended instead of dithered
---

A see-through vertex-animated model (an explosion, a flash, a model fading out) was drawn as a moving dither that only a temporal resolve smooths, so a look without one showed it as a flickering screen door. `Morph::see_through` now picks how: `dither` (as before), `blend` (laid over what is behind it by its alpha, after the solid models, farthest first) or `thirds` (blend with the alpha in three steps, as an 8-bit look does).

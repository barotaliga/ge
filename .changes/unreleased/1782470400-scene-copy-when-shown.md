---
type: Changed
title: Water, lava and slime behind a wall cost next to nothing to draw
---

`render::SceneCopy` (`render/scene_copy.hpp`) copies the frame's colour and depth for a liquid's pass only when some of what reads it shows, tested on the GPU against the frame's own depth. `Water` and `Liquids` hold one as `scene`, in place of their `scene_colour` and `scene_depth`. `render::draw_shown` draws what works over one box alone, the hot air over a lava body and the light a pool throws on its room, only when that box shows.

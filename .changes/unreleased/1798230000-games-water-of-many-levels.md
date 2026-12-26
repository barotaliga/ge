---
type: Fixed
title: Two levels of water in view each have their own reflection in Quake and Quake II
---

A flooded tunnel that opens into a pool, or two pools at different heights, no longer share one mirror that jumps from one to the other as you move: the map is drawn again for up to two levels of water at once, those that show on the screen (`brush/app/bsp_views.hpp`'s sets, picked by `render/water_views.hpp`). `create_bsp_view_targets` is now `size_bsp_views`, `encode_bsp_views` takes the sets, and `pool_in_view` is gone. `eye_water_body` answers `render::kEyeInWater` in water with no body over it.

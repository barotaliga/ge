---
type: Fixed
title: Joined bodies of water look like one
---

Water made of several bodies (a flooded tunnel into a pool, a pool in parts, a pool a step above another) no longer changes its look all at once as you move through it. The light in the water is blended between the bodies (`under_waters`), and `render/water_views.hpp` picks whose mirror and view up a game draws by which surfaces show on the screen: two levels at once, faded in and out, none when no water shows. `set_water_views` and `set_water_up_view` take a set's number. An eye in water with no surface of its own (a drowned passage under a wall) is handed to `prepare_water` as `kEyeInWater` and stays under water.

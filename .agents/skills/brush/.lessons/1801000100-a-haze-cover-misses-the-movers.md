---
title: A haze's cover read off the world misses floors that move, and a lab frame misses the smear
date: 2026-12-19
scope: kits/brush/app/bsp_fog.cpp, kits/brush/app/bsp_pool_air.cpp, engine/render/fog.wgsl
concepts: [fog-cover, haze-cover, air-tops, lid-lava-air, lid-hazes, mover-lid, froxel-history, fog-areas, start-open-door]
---

The map's tree holds only the world, so a cover worked out from `cell_of` sees no door, bridge or
platform: e1m1's slime bridge (a START_OPEN func_door brought out by a button) let the haze rise
through it until `lid_hazes` lowered the cover under each mover where it stands each frame. A haze
through a floor rarely shows in a headless `se-client` picture: the froxel fog's history (0.9 of
last frame) smears it into view only while the eye moves in the window, so film it with the
eye moving rather than chase it in still pictures (over lava, `r_fumes 0` tells the smoke apart). To stage a door in its
other place, patch its `"spawnflags" "1"` to `"0"` in the entity lump (same length) and lay the map
in a pak over the base packs.
The smoke over a lava is lowered the same way (`lid_lava_air`), at its exact room with no bleed
taken off: its march fades it out under the height it is given.

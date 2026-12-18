---
type: Changed
title: Quake III Arena's own spellings of shared settings set the shared ones (cvar round)
---

In Quake III Arena, `cg_drawGun` is the game's name for `r_viewmodel`, the cheats `cg_gunX`, `cg_gunY` and `cg_gunZ` move the weapon through `r_viewmodel_z`, `r_viewmodel_x` (turned round) and `r_viewmodel_y`, `cg_draw2D` sets `scr_draw2d` (its 1 is everything), `cg_crosshairSize`, `cg_crosshairX` and `cg_crosshairY` set `crosshair_size` (24 to our 1), `crosshair_x` and `crosshair_y`, and `cg_viewsize` is the game's own `viewsize`, so the shared sizeup and sizedown step it. Configs written for the game keep working.

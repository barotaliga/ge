---
type: Changed
title: Quake's box items in their own light, a moon view per map, the server's wind aloft
---

In Quake's classic look, a health or ammo box built of brushes is now lit by its own lightmaps, as the original draws it, instead of by the floor it stands on (a box in a dark corner was black). The `gpu-bsp` lab picks each map's best view of its moon. `sv_wind` and `sv_wind_dir` default to -1 (the map's own wind), and a value set now moves the clouds too.

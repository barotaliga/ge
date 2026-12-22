---
type: Changed
title: The map picture settings are shared by every game on kits/gen3
---

`add_gen3_map_cvars` registers `r_nocurves`, `r_lodbias`, `r_subdivisions` and the rest over a
game's own `Gen3MapSwitches`, and `bind_gen3_texture_light` registers `r_intensity`.

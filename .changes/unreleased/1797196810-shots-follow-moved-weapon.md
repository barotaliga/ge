---
type: Fixed
title: Your shots leave the weapon where you moved it
---

In Quake, QuakeWorld, Quake II and Quake III Arena your own rockets, grenades, bolts, rails and lightning are drawn from the muzzle of a weapon moved with `r_viewmodel_x`/`y`/`z` and join their true path within a few hundred units; where they fly and hit is unchanged. Quake III Arena's weapon now moves with `r_viewmodel_x`/`y`/`z` and hides with `r_viewmodel 0`; Quake II's and Quake III Arena's sway and idle motion follow `r_viewmodel_sway` and `r_viewmodel_idle` (0 turns them off). A weapon switch lowers the weapon until it is out of sight, `r_quality 0` switches weapons at once as the games first did, and `r_viewfrom` says what it needs when given anything but a place.

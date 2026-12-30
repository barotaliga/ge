---
type: Fixed
title: Wolfenstein's weapon follows r_viewmodel_fov and r_viewmodel_sway, and strafing no longer leans the view
---

In Return to Castle Wolfenstein the weapon in your hands is now drawn through its own lens
(`r_viewmodel_fov`) and stands still at `r_viewmodel_sway 0`, as in the other games. The game's own
lean when you run sideways is off by default; `cg_runroll 0.005` brings it back.

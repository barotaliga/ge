---
type: Fixed
title: toggle, inc and reset work on a game's own name for a setting
---

In Quake III `toggle cg_draw2D` and in Quake II `toggle cl_gibs` did nothing, `inc r_gamma 1` set the wrong brightness, `reset cg_draw2D` called the name unknown and `$cg_draw2D` was not replaced by its value. Every command that reads or changes a setting now takes the game's own name for it.

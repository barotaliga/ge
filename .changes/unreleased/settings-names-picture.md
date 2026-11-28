---
type: Changed
title: The picture's settings named on one pattern
---

Shooter's Edge's picture settings follow one naming pattern: the old `gl_` prefix is now `r_` (`r_anisotropy`, `r_modulate`, `r_picmip`, `r_texturemode`), a sub-setting starts with its parent's name (`r_particles_scale`, `r_drawflat_wall`, `r_drawflat_floor`, `r_fastsky_color`, `ce_reflections_strength`), and the held weapon's settings are one family under `r_viewmodel` (`r_viewmodel_size`, `r_viewmodel_offset`, `r_viewmodel_lastfired`, `r_viewmodel_alpha`, `r_viewmodel_sway`, `r_viewmodel_idle`, `r_viewmodel_switch`, and the gun's light `r_muzzleflash`). Quake's, QuakeWorld's and Quake II's own spellings still work in their game; a setting saved under one of our old names is set again by hand.

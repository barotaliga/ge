---
type: Changed
title: The held weapon has one place and one lens in every game
---

The held weapon's place is `r_viewmodel_x`, `r_viewmodel_y` and `r_viewmodel_z` in game units (right, up and forward), and its lens is `r_viewmodel_fov` in degrees across at 4:3 as `fov` is. Quake II's `cl_gun_x`, `cl_gun_y`, `cl_gun_z` and `cl_gunfov` and Quake's `r_viewmodeloffset` are those games' spellings of the same settings rather than offsets added on top, and Quake's second word (down) is turned into our up for you. `cl_gunx`, `cl_guny` and `cl_gunz` are gone; a weapon moved or a lens narrowed before has to be set again in the new units. The console gains split synonyms: one setting's value of words that sets several settings.

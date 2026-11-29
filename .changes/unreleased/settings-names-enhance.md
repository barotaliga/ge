---
type: Changed
title: Classic enhance's settings sit in their category's prefix
---

Classic enhance has no prefix of its own any more: each switch and level is named in its category, as `r_quality` is. The picture's are `r_` (`r_decals`, `r_water`, `r_water_quality`, `r_skies`, `r_fog`, `r_reflections_strength`, `r_ao_radius`), the model and texture upscales sit under their families (`r_textures_upscale`, `r_models_upscale`, `r_models_smooth`, `r_models_rounded`), the live shadows are `r_shadows_live` beside Quake's own `r_shadows`, the held weapon's light `r_viewmodel_light`, the muzzle smoke `r_muzzleflash_smoke` and the monsters' shots `r_missiles`; the 2D art is `scr_upscale`, the sound's `s_upscale` and `s_acoustics`, the whole of it `r_enhance` and the background bake `fs_enhance_auto`. The bloom and the glowing texels are switches of their own name with the amount beside them: `r_bloom` and `r_bloom_strength`, `r_glow` and `r_glow_strength`. A config that set the old names needs them set again.

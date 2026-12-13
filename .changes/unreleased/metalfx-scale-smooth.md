---
type: Added
title: MetalFX upscaling on Macs (r_scale_smooth 4)
---

`r_scale_smooth 4` hands a picture drawn below the window's size to Apple's MetalFX temporal scaler on Apple GPUs, with the same jitter and the same restart on a cut as the other temporal upscales. Where MetalFX cannot run (another GPU, no temporal scaler, sizes it refuses) the console says why once and the setting works as `r_scale_smooth 3`.

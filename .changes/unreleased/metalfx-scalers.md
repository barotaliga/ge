---
type: Added
title: MetalFX scalers on the Metal side path
---

On Apple GPUs the engine's Metal side device makes MetalFX's spatial and temporal scalers and runs a frame through one over images shared with the game's renderer: the colour, the depth (packed, since a shared surface holds no depth format) and the motion in, the upscaled image out. `gpu_features` names the scalers a GPU has (`upscaler=metalfx`), and the MetalFX verdict says whether this GPU has a temporal scaler. Where the temporal scaler runs, the verdict says yes.

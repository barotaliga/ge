---
type: Added
title: A bindless texture table and the native GPU probe
---

`gpu::TextureTable` puts textures in one table a shader reads by slot where the driver has Dawn's resource table, refusing with a reason where it does not. Beside Dawn, the engine now asks the GPU through Vulkan for what Dawn does not expose (mesh shaders, variable rate shading, a separate compute queue, shared memory and semaphores), and `gpu_features` says per feature whether this GPU has it.

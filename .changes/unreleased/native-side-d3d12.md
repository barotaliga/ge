---
type: Added
title: The native side path on Windows is Direct3D 12, sharing textures with Dawn by DXGI handle
---

`gpu::D3D12Side` opens a Direct3D 12 device on the adapter Dawn draws on. It clears RGBA8 textures in a shared heap that Dawn opens through their DXGI shared handles behind a shared fence, and takes them back behind Dawn's own fences. On Windows, `probe_native` now answers from Direct3D 12 (`probe_d3d12`): mesh shader and shading rate tiers, compute queues and sharing. `probe_vulkan` is the Vulkan probe on every platform.

---
type: Added
title: The native side path on Apple is Metal, sharing IOSurface images with Dawn
---

`gpu::MetalSide` opens a Metal device beside Dawn's through Apple's metal-cpp headers. It draws into RGBA8 IOSurface images that Dawn imports behind a shared event, takes them back behind Dawn's own events, and draws Metal 3 mesh pipelines from MSL source. On Apple, `probe_native` now answers from Metal: mesh shaders, rasterization rate maps and sharing.

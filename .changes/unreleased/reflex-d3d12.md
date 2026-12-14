---
type: Added
title: NVIDIA Reflex on Direct3D 12
---

`gpu::VendorLatency` now also asks NVIDIA's Direct3D 12 driver for Reflex, through the driver's NVAPI library: the frame sleeps until it should start, then marks its simulation start and input sample, so the input is read as late as the GPU can still finish in time. It is used where AMD's Anti-Lag 2 is not, and says which mode opened.

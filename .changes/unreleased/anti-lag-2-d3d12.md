---
type: Added
title: AMD Anti-Lag 2 on Direct3D 12
---

`gpu::VendorLatency` asks AMD's Direct3D 12 driver for Anti-Lag 2 on the device Dawn draws with: called just before a frame reads its input, the driver holds the frame back so the input is read as late as the GPU can still finish in time. On other GPUs and backends it stays off and says why.

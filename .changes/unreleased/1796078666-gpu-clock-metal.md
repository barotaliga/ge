---
type: Fixed
title: The GPU clock calibrates on Metal
---

`gpu::calibrate_clock` stamps a one-texel render pass instead of an empty compute pass, which Metal does not stamp; `gpu::rate_between` says whether the GPU's timestamps run at the CPU's rate, and the `gpu-load` lab reports it.

---
type: Added
title: Coarse shading rates for the native side path's mesh passes
---

A mesh pipeline on the Vulkan side device can shade once per 2 by 2 or 4 by 4 block of pixels where the GPU has a shading rate per draw. Where it has none the pipeline is refused with a reason, and the pass keeps full rate.

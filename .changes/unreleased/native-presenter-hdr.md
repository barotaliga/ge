---
type: Added
title: HDR on the native presenter
---

The Vulkan side path's presenter shows an HDR image (RGBA16F, linear) on a swap chain in scRGB where the window offers it and HDR is asked for, and clamps it into the 8-bit swap chain where not; the presenter's info says which. This is how HDR reaches Linux, where Dawn's own swap chain is sRGB only.

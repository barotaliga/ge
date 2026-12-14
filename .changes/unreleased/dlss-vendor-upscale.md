---
type: Added
title: DLSS as an opt-in upscaler on the Vulkan side device
---

Builds configured with `-DGE_DLSS=ON` fetch NVIDIA's DLSS SDK at configure time (it is never in the tree) and link it into MPL programs through `ge_link_vendor_upscalers`. On an NVIDIA GPU under Linux the Vulkan side device opens it, and `render::VendorUpscale` upscales the frame with it in place of the TAA-U resolve: colour, reversed-z depth and motion are shared with the side device, and DLSS writes the output the post pass reads. Elsewhere, setting it up says why, and the resolve stays.

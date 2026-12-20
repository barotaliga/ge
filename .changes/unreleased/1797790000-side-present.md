---
type: Added
title: A window's frames shown by the native presenter
---

`gpu::Surface::present_by_side` switches a window's frames to the Vulkan side device's own swap chain: each frame Dawn drew is copied into a shared side image where the drivers share, read back and written with `VulkanSide::write_image` where they cannot, and a resize remakes the side's swap chain. HDR frames go the same way in RGBA16Float, shown in scRGB where the window has it (M105m).

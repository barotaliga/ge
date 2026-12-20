---
type: Added
title: Dawn's frame shown by the native presenter
---

`render::present_side` shows a frame Dawn drew through the Vulkan side device's own swap chain: copied into a shared side image where the drivers share, read back and written with `VulkanSide::write_image` where they cannot (M105m).

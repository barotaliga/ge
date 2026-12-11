---
type: Added
title: The native presenter on Vulkan, the side device's own swap chain
---

`VulkanSide::make_presenter` makes a swap chain of the side device's own on the game's X11 or Wayland window (the platform layer's `NativeWindow`), or on a headless surface. `present` copies a side image into the next swap chain image, scaled where the sizes differ, and queues it. With vsync off it picks mailbox or immediate where the surface has one. `can_present` says whether the driver has surfaces and swap chains for it.

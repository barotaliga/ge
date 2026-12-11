---
type: Added
title: The native Vulkan device and Dawn hand a shared image back and forth each frame, fenced
---

`gpu::VulkanSide::share` now fences the hand-over with a semaphore Dawn waits on, and the image goes back with the new `give_back`. That ends Dawn's access and turns Dawn's fences into semaphores the side device waits on before it draws into the image again. The same Dawn texture is reused from frame to frame.

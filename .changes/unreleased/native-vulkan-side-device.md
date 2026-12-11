---
type: Added
title: A native Vulkan device beside Dawn that draws mesh shaders and shares its images
---

`gpu::VulkanSide` opens a Vulkan device on the GPU Dawn draws on, makes images in shareable memory, draws into them with mesh-shader pipelines, and hands them to Dawn as textures over the same memory. Dawn's device asks for the shared texture and shared fence features where the platform has them. A driver without shared semaphores imports but cannot use a shared image, so the side path reports that it cannot share there.

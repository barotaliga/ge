---
type: Added
title: Side compute dispatches write images
---

The native Vulkan side path's compute dispatches write images too: an image made for compute (`SideImageUse::compute`) is bound after a pipeline's storage buffers, so a pass computed on the side can be shared with Dawn's frame.

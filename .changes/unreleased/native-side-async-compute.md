---
type: Added
title: Async compute on the native side path's Vulkan device
---

The Vulkan side device makes compute pipelines from SPIR-V and submits dispatches that return at once with a ticket to finish. They run on a compute queue of their own where the GPU has one, and on the drawing queue where it does not.

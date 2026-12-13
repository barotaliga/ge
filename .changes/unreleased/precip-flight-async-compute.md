---
type: Added
title: The precip flight on the side device's async compute queue
---

An engine WGSL pass can be compiled to SPIR-V by Tint at build time (`ge_wgsl_spirv`) and run on the native Vulkan side device's compute queue. The precip flight is the first: from the same start and parameters its particles match the frame's own flight bit for bit. The side's compute pipelines also take uniform buffers and a named entry point, and a buffer can be written between dispatches.

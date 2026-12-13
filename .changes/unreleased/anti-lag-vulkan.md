---
type: Added
title: AMD Anti-Lag on the Vulkan presenter
---

The native Vulkan presenter's low-latency mode now uses AMD's Anti-Lag (`VK_AMD_anti_lag`) where the driver has it and NVIDIA's Reflex is absent: `latency_sleep` holds each frame's start back before the input is read, and the present is reported with the frame's id. `PresentInfo::anti_lag` says when it is on.

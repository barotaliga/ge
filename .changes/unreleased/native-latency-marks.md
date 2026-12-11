---
type: Added
title: The native probe reads the vendors' latency marks
---

`NativeCaps::latency` names the frame-latency marks the GPU's driver takes: Reflex (`VK_NV_low_latency2`, or an NVIDIA GPU on Direct3D 12) or Anti-Lag (`VK_AMD_anti_lag`, or an AMD GPU on Direct3D 12). The vendor SDKs' verdict now says "not here" on a GPU without them, and that the feature waits on the native presenter on a GPU with them. `native_line` ends with `latency-marks=<kind>` where there are marks.

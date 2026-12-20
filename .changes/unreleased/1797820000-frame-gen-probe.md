---
type: Fixed
title: The Mac's frame interpolator found by a trial
---

Where MetalFX's device check answers no on macOS 26, the probe makes a trial frame interpolator and takes MetalFX's frame generation if it is made; otherwise `NativeCaps::frame_gen_why` says which step refused, the native line and the gpu-modern verdict show it, and the Mac test fails on Apple silicon instead of skipping (M105i).

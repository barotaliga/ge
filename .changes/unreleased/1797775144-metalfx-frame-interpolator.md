---
type: Added
title: MetalFX's frame interpolator on the Metal side path
---

The Metal side path makes the frame between two drawn ones with MetalFX's frame interpolator on macOS 26 and iOS 26 (`MetalSide::make_interpolator`, `interpolate`), over the same shared images as the MetalFX scalers. The native probe reports it (`frame-gen=metalfx`), and the frame-generation verdict says when a Mac lacks it. metal-cpp is pinned at its macOS 26 release. The window does not present the made frames yet.

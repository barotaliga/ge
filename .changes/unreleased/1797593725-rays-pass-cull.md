---
type: Fixed
title: Half-size traced shadows no longer cost more than full size
---

The half-size shadow pass (`r_raytrace_half 1`) traced every light at every pixel; it now skips lights out of reach or facing away, as the full-size path does.

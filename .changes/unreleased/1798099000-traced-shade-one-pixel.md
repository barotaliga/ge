---
type: Fixed
title: No more very slow frames with ray tracing on where something thin stands before the sky
---

With `r_raytrace` on, a single pixel of something one pixel wide in front of the sky could take a third of a second to shade, at the start of some maps. Such a pixel is now left unshaded and the frame takes a few milliseconds as elsewhere.

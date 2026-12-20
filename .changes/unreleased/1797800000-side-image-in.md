---
type: Added
title: A side device's pass taken into Dawn's frame on any driver
---

`render::take_side_image` gives Dawn the side device's image as a texture: the shared one where the drivers share, a host copy where not. A mesh-shader pass drawn on the side composes into Dawn's frame with its depth, the same picture as Dawn drawing it (M105l). `draw_dawn_meshlets` with no clear colour draws over what the targets hold.

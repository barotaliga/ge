---
type: Added
title: Virtual textures read one texel at a time, and keep sRGB pages
---

`vt_texel(texel, mip)` reads one unfiltered texel of a virtual texture for shaders that fetch texel by texel. It marks the page it reads, and falls back to the nearest resident ancestor while the page streams in. `VirtualTextureDesc::srgb` stores the pages in an sRGB atlas, so reads return linear colour.

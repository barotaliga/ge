---
type: Added
title: Streamed map textures (r_virtual_textures)
---

With `r_virtual_textures 1`, a map's textures stream to the graphics card a page at a time as they come into view, so the enhanced textures of a big map need only a small, fixed part of the graphics memory. Takes effect on the next map.

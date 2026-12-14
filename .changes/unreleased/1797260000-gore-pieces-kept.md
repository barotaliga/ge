---
type: Changed
title: Torn bodies in Quake III Arena cost half as much a frame
---

With `r_gore` on, a piece of a torn body that lies still is no longer rebuilt every frame: it is drawn again as it was, and only recoloured when a shot's light passes. On the `four` demo the gore's share of the world's frame on the CPU drops from 1.9 ms to 1.0 ms, with the same pictures.

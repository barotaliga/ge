---
type: Changed
title: Quake III maps read their textures faster
---

A Quake III Arena map's textures are decoded side by side and its texture atlas is built side by side,
and the lamps' colours are averaged by a table instead of a power a texel: the same picture, about
a fifth of a second less of the map's read in the container.

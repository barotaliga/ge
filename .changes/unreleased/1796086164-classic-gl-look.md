---
type: Added
title: The classic 3D-card look for Quake and Quake II
---

`vid_ref gl` (Quake II's name for the switch, now every game's; `vid_ref soft` is the software look) draws the classic look as the games' 3D-card renderers did: textures filtered inside the nearest mip, Quake's brighter texel gamma, its light never brighter than a texel's own colour, no fullbright texels and no pull to the palette. Against GLQuake, Quake's maps go from 0–21% to 89–99% of pixels within 4 levels; Quake II's city1, jail1, base3 and bunk1 reach 97–100% against its GL renderer.

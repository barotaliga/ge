---
title: What the frame draws past its surfaces is overwritten where a map has a far land
date: 2026-12-24
scope: kits/bsp/app/sky_behind.cpp, games/shooters_edge/client/world/world_draw.cpp
concepts: [sky-scene, far-land, engine-sky, sky-behind, sky-motion]
---

`encode_sky_behind` puts the far land's finished picture over every pixel the frame left empty, so a
sky meant to be seen past that land is drawn in the land's own view (`encode_sky_scene`), and the
frame's motion for it is written with that picture. Judge it from a spot high enough to see over the
walls: most player starts show no far land at all.
`gpu-bsp --skies=<names> --skies-on=fixture --width=160` measures a new mood's white with no packs;
measure `maroon` beside it to know the run is right.

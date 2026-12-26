---
title: A Quake III Arena model shown small in 2D goes through the banner's drawer, not through painted passes
date: 2026-12-26
scope: games/shooters_edge/q3/menu/q3_banner.hpp, games/shooters_edge/q3/client/q3_hud_figures.cpp
concepts: [q3, hud, figure, model, material-stages, cpu-raster, cost, mirror, light, culling]
---

A material's stages painted into one picture and drawn by `overview::draw_turned` cannot mirror, shimmer or
hold a full colour beside a lit one; a pass for each of those cost 12 ms a frame at 1080p. `draw_q3_banner`
works every stage at each pixel in one go, was already there for the menu, and came out three times
closer to the original besides. Look for a drawer the module has before adding a pass to another.

- The packs' triangles go round counter-clockwise on the screen seen from the front; a wrong sign shows
  as a picture of the far side, which the unit tests' own cards do not catch: score it against the original.
- A pose's axes are ahead, left, up; `Q3BannerLayer::gain` is 2 for a script's full colours
  (`rgbGen identity`), 1 for the light scale's.

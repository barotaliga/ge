---
title: A game's moving light may be a share of the wall's own light, not light of its own
date: 2026-12-04
scope: genres/brush/app/bsp_draw.hpp, genres/brush/app/bsp.wgsl, games/shooters_edge/client/world_materials.cpp
concepts: [modern-look, dynamic-light, of-wall, muzzle-flash, dark-wall, lightmap-share, stage-two-flashes]
---

A 46 map's game lights a wall by adding the wall itself times the light's colour: a dark wall
stays dark, a bright one doubles. A frame that adds the light's colour as light of its own
matches it on the wall it was fitted on and overshoots on every darker one. Mark such a light
(`DynamicLight::of_wall`) so the shader adds a share of the face's lightmap light. When a
light looks too strong in a staged picture, count the lights first: two flashes on one frame
tripled a wall and clipped it flat, which the game's own picture does as well.

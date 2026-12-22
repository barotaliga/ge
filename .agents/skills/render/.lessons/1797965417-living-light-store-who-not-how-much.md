---
title: Store which lamps a wall sees, never how bright it is, and every lamp can change for free
date: 2026-12-22
scope: engine/relight, engine/render/relight.cpp
concepts: [relight, living-light, visibility, shadow, bounce, lightmap]
---

A baked brightness mixes the lamp's level, its colour, the falloff and the shadow in one number, so
its shadow edge can only be as sharp as its grid and a lamp that flickers needs a second map. The
living light keeps the shadow alone (a tile's lamps, and view points only where one of them is
partly hidden) and works the rest out per pixel. Two rules that follow:

- Whatever is kept as light (`rest`, the bounce) is in units of the lamps AS BUILT. Every live part
  is divided by the tile's gain before it is added, or a room whose lamps are out keeps a pale wedge
  at each tile whose gain differs from its neighbour's.
- Look at a room with every lamp at level 0 (`gpu-relight`'s `dark` shot). Everything that shows
  is a term that forgot to follow its lamp.

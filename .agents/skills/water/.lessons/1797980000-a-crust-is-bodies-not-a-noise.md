---
title: A crust that must feel solid is moving bodies on one shared tile, not a noise
date: 2026-12-22
scope: engine/water/lava_rafts.cpp, engine/render/lava.cpp, engine/render/lava.wgsl
concepts: [lava, crust, rafts, tile, shared-lake, torus, heat-map, level-offset]
---

A Voronoi crust on a flow map can only slide and crossfade: nothing collides, tips or breaks, and what
falls in has to be faked over it. Bodies on the CPU (a few hundred discs with an outline of their own on
a repeating 51.2 m tile, 0.4 ms a 30 Hz step) do all of it from one rule, and one lake serves every pool
of the same look: a pool lies on the tile by an offset hashed from its level, so two pools never show
the same plates. The GPU gets the bodies as rows and builds a map of the nearest four a texel; the
surface then evaluates only those. Commit the lake's warm-up only where its maps are encoded: a frame
prepared and never encoded otherwise uses up the steps the cold heat map needed.

---
title: A sky face hides what is behind it only while its depth stands; find what showed by lines of sight
date: 2026-12-23
scope: kits/bsp/app/bsp_sky_wall.cpp, games/shooters_edge/client/world/world_draw.cpp, kits/bsp/light_sources.cpp
concepts: [sky-wall, open-sky, close-sky, seen-through-the-sky, dm3-red-armour, sky-lamp, widen-sky-lights]
---

The engine's sky fills pixels at the cleared depth, so sky faces were cleared right after the world
and every figure and flame drawn later stood on the sky. Draw figures first, then `open_sky`, then
the sky, then `close_sky`. A new pass that wants the empty pixels goes between the two.
Drawing every map to look for more takes a day in software. Instead cast lines from spots in the
open to every item: the first face met is a sky's front and no other front is met before the item.
Back faces do not hide (that is how a closed room shows), and the servers' visibility cut leaves
more in than the map's own set: an item it calls unseen can still be drawn.
A light under a sky is one of many over a wide face: as a small lamp it cuts hard edges into the
walls. `widen_sky_lights` gives it the free way along its face, and keeps its light 5 m off.

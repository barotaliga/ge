---
title: A way a new bot map loses may have run through a wall; ask the brushes before mending it
date: 2026-12-23
scope: kits/gen3/botmap_space.cpp
concepts: [bot-map, botmap, open-area, sliver, near-parallel, phantom-way, route-compare]
---

Building fewer open areas cost mp_village 350 routes. Walking an old route step by step and asking
the new map at each step where the goal is lost names the spot in a minute; a grid of floor heights
there, read straight off the grown brushes, says whether the way was ever real. Two of the three
spots looked at were a 47 unit block and a slope of 51 degrees that a wide area had covered. The
third was real: a sheet of wall 0.015 thick between two planes a hair apart, seen as a fall that
stops in the air (`aas_trace` ends where `aas_area_at` still gives an area below). Compare planes
where the face is, never by their distance at the map's middle. When counting routes, let a goal
stand in water too, or a pool reads as a lost place.

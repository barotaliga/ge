---
title: In a version 38 map opacity and flags belong to the face; the same texture is glass here and solid there
date: 2026-12-23
scope: kits/brush/read_v38.cpp, kits/brush/map.hpp, kits/brush/app/draw_data_faces.cpp
concepts: [texinfo, see-through, opacity, family, sky, depth, clouds]
---

`Texture` is made one per NAME, so anything a texinfo says that is folded into it (the smallest opacity
of all, once) leaks onto every other face with that name: demo3's solid screens were drawn as glass.
Keep it on `Surface` (`alpha`, `lamp`). To find such a fault, cast the pixel's ray through the BSP and
print the hit face's texinfo beside the other texinfos of the same name.

A sky pushed behind everything needs a depth, not zero: the engine's own cloud pass fills every pixel
whose depth is about zero, so a sky at 1e-9 is painted over with clouds. `sky_set_back` puts it far past
the walls instead. Pushing it back is for maps of that family alone: Quake's sky faces hide what is behind. And a distance does not keep
clouds off for good (a low one hangs nearer): the frame draws no cloud over a pack's own sky at all.
Run the map tour again after merging main when either side touched a sky.

---
title: Nothing the look depends on may belong to the body the eye is in
date: 2026-12-25
scope: engine/render/water_views.cpp, engine/render/underwater.cpp, kits/brush/app/bsp_views.cpp
concepts: [water, joined-bodies, tunnel, planar-mirror, jump, occlusion-query, under-waters]
---

A picture that flips between two steps under water means some part of the look is one body's, picked by
nearness: the light in the water, the net of light, the mirror. Find it by views a few units apart
(`se-client --views`) either side of the flip. A flooded tunnel's top is rock: its box is always the
nearest "surface" and it never shows a pixel, so rank surfaces by what an occlusion query says is
drawn, never by the box.

Walk the way between two pools end to end, not only their middles: the leaves under a wall belong to no
body, and the water vanished there for a few steps (`kEyeInWater`).

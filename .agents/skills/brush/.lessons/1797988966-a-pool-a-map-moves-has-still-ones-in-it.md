---
title: A pool a map raises or drains is a brush model with still pools of the world sunk in it
date: 2026-12-23
scope: kits/brush/app/bsp_liquids.cpp, kits/brush/app/draw_data_faces.cpp
concepts: [func-water, moving-pool, move-liquids, mover, lava, slime, heat-haze, scene-copy]
---

Only the world's level tops used to become liquid bodies, so Quake II's `func_water` pools (fact1, power2,
waste3) kept the pack's picture in the modern look. A model's top is the up-facing face at the model's own
upper bound; its other up-facing faces are the inside of its bottom. Such a map also keeps shallow world
pools under the one that drains, so pools overlap on the plan: the heat haze of one read the scene as it was
before any liquid was drawn, and walls under the lava stood up out of the other as curved blades (the air
now leaves the pools beside it alone). Straight geometry with curved edges in a picture is a bent read of a screen copy, not a mesh: look at the passes that
read one. A map's moving pools start to move at once when a `trigger_always` fires them, so a lab's
picture of one is taken part way down.

---
title: The frame's one mirror goes to the pool in view, and flat patches mean a pool has none
date: 2026-12-21
scope: games/shooters_edge/client/world_extras.cpp, kits/brush/app/bsp_liquids.cpp, engine/render/water.wgsl
concepts: [water, planar-mirror, reflection, pool, mirror-pick, patches]
---

Flat pale patches with sharp, wavy edges on a pool are the room's flat light, the fallback where a
reflection found nothing. Before touching the shader, ask which pool holds the frame's one planar
mirror: print `view_body`'s pick beside the bodies' boxes. Nearest to the eye was the wrong rule (a
pool past the wall behind won it); it is now the pool that fills the most of the view. Two pools at
different levels both in view still share one mirror, and the other keeps the fallback.

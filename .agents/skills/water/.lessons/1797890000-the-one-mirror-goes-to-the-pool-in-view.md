---
title: Flat pale patches on a pool mean it has no mirror; ask which pools hold them
date: 2026-12-21
scope: games/shooters_edge/client/world/world_extras.cpp, kits/bsp/app/bsp_liquids.cpp, engine/render/water_views.cpp
concepts: [water, planar-mirror, reflection, pool, mirror-pick, patches]
---

Flat pale patches with sharp, wavy edges on a pool are the room's flat light, the fallback where a
reflection found nothing. Before touching the shader, ask which pools hold the frame's mirrors: print
`pick_water_views`' answer in `draw_water_views` beside the bodies' boxes. Nearest to the eye was the
wrong rule (a pool past the wall behind won it, and a flooded tunnel's own rock roof); the levels that
show on the screen have them now, two at once.

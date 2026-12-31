---
title: Rules with no program keep a figure's frame in the world row; read it there, and filter a held skin by the look
date: 2026-12-20
scope: games/shooters_edge/client/effects/world_fx_scene.cpp, games/shooters_edge/client/world/world_draw.cpp, engine/render/viewmodel.wgsl, kits/bsp/app/casters.cpp
concepts: [own-shadow, placed-of, world-row, frame, held-weapon, viewmodel-filter, crisp, caster-fade, hold-casters, speck-size]
---

`field_named(l, e, "frame")` reads only a program's fields: Quake II's rules have no program VM, so
anything placing a figure off it (the own shadow's `placed_of`) stood on frame 0. Read
`server->world.entities[e]` when `program_vm(l)` is null, as `place_models` does; check with a lab
film that the frame changes. The held weapon's skin follows the world's filter (`HeldDraw::smooth =
!o.crisp`); `smooth` is a WGSL reserved word. Figure shadows' cube rows change hands through
`hold_casters` so a steady light fades (0.4 s) rather than pops. Speck growth with depth and soft
dots are the classic look's only: in the modern look they turn sparks into blobs.

---
title: A reflection off the screen falls back to the room round the eye, drawn a few faces a frame
date: 2026-11-29
scope: engine/render/room_probe.hpp, engine/render/wgsl/room_probe.wgsl, plugins/brush/app/bsp_views.cpp, plugins/brush/app/bsp.wgsl, engine/render/beams.wgsl, engine/render/water.wgsl, games/shooters_edge/client/world_draw.cpp, games/shooters_edge/labs/gpu_se_blood_lab.cpp
concepts: [room-probe, reflection-fallback, cubemap, second-view, pipeline-manifest, gpu-cost, blank-binding, se-blood]
---

- A screen-space mirror vanishes when the view tilts away from what it mirrors; the fix is a
  colour cube with the distance in alpha, drawn FROM THE EYE (no centre for readers to carry),
  marched like the screen where the screen's share is short (`probe_along`). Readers bind a
  1-texel blank cube when it is off and test `textureDimensions < 2`, as the mirror's 1 x 1 does:
  no uniform flag, and the pictures stay as they were.
- A face drawn from a second view must not bind the texture it writes: draw into the face's own
  target (`BspView`), then a keep pass copies it into the cube's layer.
- The cost is the map's draws and vertices six times over, not its pixels: six 128-texel faces a
  frame cost 0.9 ms at 1440p on the M3 Max, two a frame in turn 0.35 ms, the same picture.
- Every pipeline is made at load (`created mid-run, after end_load` is an error): make the probe
  with the map, draw it only while its cvar is on.
- `se-blood`: `scene.models[0]` is the bleeding body (keep it first); blood decals mark the world
  only, so a room whose floor is a brush entity shows no pool (`--at=button` on e1m3); e1m4's first
  button is a red-diamond one with a world floor before it.

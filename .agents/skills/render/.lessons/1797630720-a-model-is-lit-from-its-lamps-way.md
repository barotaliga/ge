---
title: A classic model's light has one made-up way; the modern look turns it toward the lamps that cast its shadow
date: 2026-12-18
scope: games/shooters_edge/client/world/world_models.cpp, games/shooters_edge/client/figures/model_lamps.cpp, engine/render/morph.wgsl
concepts: [model-light, self-shadow, shade-dir, morph, frame-lights, line-clear, bounce]
---

A morph model is lit as one draw: `ambient` plus `shade` along one `shade_dir`, no per-pixel
lamp and no shadow map on it. Shooter's Edge filled that from the floor's light with a fixed way
(above and toward the eye), so in the modern look the floor showed a figure's shadow from a torch
while the figure's own side away from the torch stayed lit: "models don't shadow themselves".
`model_lamps.hpp` now takes the lamps' share and way from bsp_draw's `frame_lights` (those that
throw the figures' shadows) and moves that share to the lamps' way, keeping the bounce.

- Test a lamp's line to the model from 16 units out of the lamp: a wall torch's light entity
  stands in its wall, and `line_clear` from it is never clear.
- A torch beside a model may still be on the far side of a pillar: check the floor light under
  the model (`light_under`) before calling a lamp "near" (e1m2's health box at 960,704).
- `GE_DBG_*`-style prints in `prepare_models` with one `se-client` view are the quickest way to
  see each model's share and way; the negative entities are the torches' own flames.
- Parts casting on each other (an arm on the chest) need a shadow map the morph pass reads: an
  engine change (render/morph), so an MPL session's.

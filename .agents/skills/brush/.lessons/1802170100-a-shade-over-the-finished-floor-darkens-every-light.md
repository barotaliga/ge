---
title: A shade laid over the finished floor darkens every light there; weigh it by its own light's share
date: 2026-12-27
scope: kits/brush/app/ground_shades.wgsl, engine/render/wgsl/relight_body.wgsl
concepts: [ground-shade, contact-shadow, over-pass, round-share, direct-light, rocket-light, torch]
---

An over-pass only multiplies what is drawn, and the lit pass does not keep its lamps apart from the
room's light. To darken one part alone, work the parts out again at the point: the figure's own
`relight.bodies[k]` names its four lamps and holds the room's light, so `relight_lamp` and
`relight_room` with an upward normal give the floor's shares for a few pixels, no wider target
needed. A figure's own gun flash is left out of its body's lamps: pass the moving lights within its
round beside them, or the shade stays black in the flash.
Judge it with a rocket beside the figure (se-stage, two bodies, the far one firing) and by a wall
torch on e1m3 (-544 -82 -4): the side to the light clean, his cast shadow left on the other.

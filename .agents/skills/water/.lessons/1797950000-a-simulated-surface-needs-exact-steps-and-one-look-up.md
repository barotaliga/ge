---
title: A pool's water is one simulated field read by everything, stepped exactly in the frequency domain
date: 2026-12-22
scope: engine/render/water_sheet.cpp, engine/render/water_sheet.wgsl, engine/render/water_net.wgsl
concepts: [water, fft, simulation, walls, caustics, photon, rings, torus, lab]
---

Waves summed by a pixel, by the caustics and by the shafts were three costs for one surface. A field
stepped in the frequency domain is exact for any step, so the frame rate and a cut never matter, and
a wall is only the water's mirror image written past it before the step.

- A lab's single frame stands at one clock: rings, rain and walls handed in must still be laid, by a
  step of no time, or the picture shows none.
- The way the sun goes DOWN is `body.key`, y negative. Where a point's light crossed the surface is
  `xz + key.xz / key.y * depth`: the wrong sign keeps the net on the bed plausible and only shows in
  the shafts, which stop fanning from the sun.
- Light thrown past a wave's focus blurs into nothing: each depth is thrown off the surface eased to
  the waves that focus there, never off the whole surface.
- A walls' map smaller than the wide window makes everything past it dry; a map that does not hold
  every wall must say so and call the rest open water.
- Judge light off the water in a cave lit by torches (e1m4), not only under a sky: a dapple that also
  darkens reads as spots of paint, so it only ever ADDS light, softly, and stretched tall on a wall.
- Shafts belong to a sun. A room's soft light has no beam, and marching one tints the whole view.
- Count the draws a frame over a demo, not in one view: a cave's water is dozens of bodies, and light
  that is added once a body was added eight times over, which was both the glitter and the cost.

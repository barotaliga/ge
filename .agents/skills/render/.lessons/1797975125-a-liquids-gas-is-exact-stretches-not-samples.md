---
title: A march through a layer of gas takes each stretch's exact integral, and borrows its noise from a texture the frame has
date: 2026-12-22
scope: engine/render/slime_air.wgsl, engine/render/slime_under.wgsl, engine/render/slime.wgsl
concepts: [march, fumes, dither, noise, varying, cost, llvmpipe]
---

The slime's vapour was first 14 dithered samples a ray with two hash noises each. It cost as much as
the whole surface and showed the dither as a hatch wherever the ray was long (a frame with no
temporal pass keeps it). What fixed both:

- The density falls off with height alone, so each stretch's share is an exact integral
  (`layer_over`); only what varies along the plan is sampled, faded to its mean when a stretch is
  longer than its features. Five stretches are then enough.
- Its wisps are reads of the field's pigment, a noise that already exists and already turns. A hash
  noise is eight hashes; a read is one.
- The ray is clipped to the height where the gas can still be seen, which the CPU bounds
  (`Slime` hands the most any of it reacts).
- The light (the sun through the clouds, the sky, the white face's luminance, the look's own colours)
  is worked out in the vertex stage: a pixel's march to the clouds cost more than the slime's own
  shading.

To find which part costs, patch the shader's text inside the built executable at the same length
(`if (x)` to `if (false)`) and time each copy: no rebuild. On a busy machine compare the process's
CPU time with the liquid on and off in alternate frames, not a pass's wall time.

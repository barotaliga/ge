---
title: A material's noise is one seeded table on CPU and GPU, and its normals are normalized the quick way
date: 2026-12-23
scope: kits/brush/app/lattice_noise.hpp, kits/brush/app/material.wgsl
concepts: [noise, lattice-noise, deform-normal, wave-noise, flicker, flag, quick-inverse-root]
---

A hash of our own looks as lively as the original's noise, but a flag whose shine is stretched nine
times over it differs in every highlight (q3tourney6_ctf-7: 94.2% within 4 levels). The original's
values come from the C library's generator with a fixed seed, so `lattice_noise.hpp` works them out
and `material.wgsl` binds the same tables. The last 0.4% was the leaned normal's length: the
original takes it by its quick inverse root, 0.2% off, and the environment coordinates times nine
show it. Use `quick_inverse_root` wherever a normal feeds `tcGen environment`.

---
title: Smoke that seeps from a thing is laid by the clock, not by distance, and thins with the thing's pace
date: 2026-12-23
scope: engine/render/strand.hpp, engine/render/strands.cpp, engine/render/strands.wgsl
concepts: [strand, smoke, wisp, barrel, line, linger]
---

A strand laid by distance is right for a rocket and wrong for a hot barrel: a still gun lays one node,
so its smoke is a ruler-straight segment, and a moving gun draws an unbroken line that hangs in the
world. A seeping look sets `every_s` (a node a beat, moving or not) and `stir_mps` (the pace past
which the air stirs it into nothing). Judge it in both states: `gpu-strands --shots=barrel` stands,
walks and runs. A film of a moving view may hold the gun still while its effects settle; film with
`--fire-after` past the settling, or the puff you see was laid by a gun at rest.

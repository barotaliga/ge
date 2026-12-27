---
title: A shader drawn into a pass with two targets writes both, even one whose write mask is none
date: 2026-12-27
scope: kits/brush/app/ground_shades.wgsl
concepts: [write-mask, motion, targets, lavapipe, taa, blocks]
---

A fragment shader with no `@location(1)` in a pass whose second target has `writeMask = None` is valid,
but on lavapipe the target was spoiled in whole 64 x 64 blocks: the motion under the draw was wrong, and
the smoothing over frames showed rows of torn texture in squares. Return a zero for the target as the other
passes do. To tell such a fault from one of the shader's own, return a constant: the blocks stayed.

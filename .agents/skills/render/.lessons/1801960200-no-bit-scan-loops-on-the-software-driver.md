---
title: A loop over a mask's set bits crashes the software driver when the mask is empty
date: 2026-12-23
scope: engine/render/living_fog.wgsl
concepts: [wgsl, lavapipe, loop, crash, compute]
---

`while (mask != 0u) { let g = firstTrailingBit(mask); ... table[g] ... }` ended in a SEGV inside
lavapipe's own code (an ASan stack of `<unknown module>` and libvulkan_lvp only) in the frames where
every lane's mask was 0: a lane at rest still works out the index, and `firstTrailingBit(0)` is
0xffffffff. Count instead: `for (g = 0; g < N && (mask >> g) != 0; g++)`. A lab that always has a
guest never showed it; the unit test, which has frames without one, did.

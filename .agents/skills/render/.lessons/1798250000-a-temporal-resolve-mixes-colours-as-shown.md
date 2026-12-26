---
title: A temporal resolve mixes, filters and clips colours as shown, never as light
date: 2026-12-26
scope: engine/render/taa.wgsl, engine/lab/labs/gpu_bright_edges_lab.cpp
concepts: [taa, stair-steps, hdr, lanczos, catmull-rom, history, bright-edge, tone]
---

A lamp several times past white against a dark frame kept its stair steps however many jittered
samples crossed the edge: averaged as light, a sliver of lamp is all lamp, and a Lanczos lobe's
negative weight then clamps the neighbour to black. Weighing by inverse brightness hides it only
in a still: the history's bilinear taps still mix light in the texture unit, so in motion the lamp
grows each frame. Bend every texel first (loads, not filtered taps), mix, unbend to store. Clamp the
history to its nearest four texels: an overshoot past 1 explodes when it is unbent. Judge it with
`gpu-bright-edges` (a truth of 64 sub-pixel draws averaged in display light), still AND sliding.

Judge it with the post pass's sharpening ON, as a game shows it (the lab's `--sharpen`): a resolve
already at its sharpest looked right alone and came out of CAS with a tenth of its edge pixels
stepped; a slightly wider window at full size gave the smoother AND the truer edge.

Loads for every moving pixel cost 0.8 ms a frame at 3456x2168 on an M3 Max (a demo showed it; a
still view hid it): below the bend light and shown are the same numbers, so only a pixel with
something bright in its 3x3 needs the loads, and the lab's numbers stay the same.

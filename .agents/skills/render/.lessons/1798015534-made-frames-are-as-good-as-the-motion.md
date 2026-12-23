---
title: A made frame that looks like a blend of two is a motion target reading zero, not a bad interpolator
date: 2026-12-23
scope: engine/render/frame_gen.cpp
concepts: [frame-generation, motion-target, zero-motion, doubled-image, frame-interp, window-check]
---

In the window every made frame was doubled while the synthetic test was right. Reading the packed
motion image back showed zeros across the whole world: a material may write a constant zero motion,
or the caller may hand the draw no last frame's matrices, and nothing complains, because TAA only
softens. Before tuning a maker, dump the packed motion of a turning view and check it is not zero.
On lavapipe also hold a maker to a synthetic half-way picture with a known answer
(`render_frame_interp_test`), and compare it with a plain blend: a pass that only blends is about
20 dB there, a working one past 40.

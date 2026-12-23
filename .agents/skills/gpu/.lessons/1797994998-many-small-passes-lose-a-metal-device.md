---
title: Dozens of small compute passes in one frame can lose the device on Metal
date: 2026-12-23
scope: engine/render
concepts: [metal, device-lost, compute-pass, warm-up, insufficient-memory]
---

A simulation's warm-up of 25 steps a field, each step a compute pass of its own, lost the device on an
M3 Max ("Insufficient Memory", kIOGPUCommandBufferCallbackErrorOutOfMemory) in most runs with most of
the memory free. The same steps as dispatches of ONE pass never did (20 runs), and neither the debug
layer nor shader validation said anything. The software adapter shows none of it. Put a chain of steps
in one pass, and cap the steps a late frame may catch up. To find such a fault with no Mac at hand:
one build with an environment switch per suspect part, run several times a value.

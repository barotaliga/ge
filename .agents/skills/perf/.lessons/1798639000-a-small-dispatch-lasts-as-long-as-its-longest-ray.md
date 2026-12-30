---
title: A small dispatch lasts as long as its longest ray, so send fewer and larger ones
date: 2026-12-30
scope: engine/render/cloud_dome.cpp, engine/render/wgsl/cloud_march.wgsl
concepts: [gpu, compute, dispatch, latency, slices, amortize, mean, median]
---

- Work spread thin over frames (12 000 rays a frame) does not fill a big GPU. On the M3 Max a layer's slice
  took about 0.3 ms with one group of rows or four; layers in dispatches of their own that write one
  texture wait for each other. One dispatch for all, a quarter as often, cut the march from 0.57 to 0.08 ms
  a frame; a third less work in the shader cut 0.01 to 0.05.
- The software adapter shows none of it: there the time follows the work.
- Judge such a pass by the MEAN: the median drops the frames that pay.
- One trial build with the variants behind environment variables, one script and three rounds in turn,
  answered everything in a single run on the real GPU. Take the variables out before the pull request.
- "Illegal instruction" from generated code under llvmpipe is the driver's guess at the processor, not
  our code: `VK_DRIVER_FILES=` another lavapipe's icd file runs.

---
title: On lavapipe a pass drawn right after a depth pass reports that pass's raster as its own
date: 2026-12-18
scope: engine/render/morph.cpp, engine/lab/labs/gpu_morph_lab.cpp
concepts: [gpu-timing, lavapipe, llvmpipe, pass-timer, gpu_span_ms, self-shadow, depth-pass, cost]
---

The self-shadow tiles (render/morph's "morph.shadows", 64 small depth draws) made the next pass,
"morph", read 4.3 ms more on lavapipe even with `self_lit` returning 1 before any work: the
software rasterizer bins a pass and runs it late, so the time lands in the pass after it. The
whole frame (`FrameStats::gpu_span_ms`) moved by only about 1 ms. Judge a new pass's cost by the
frame's span, the least of several frames each way with the same light, never by the next pass's
own row.

- A depth tile drawn from a light keeps the faces turned AWAY from it (here `CullMode::Back` with
  the engine's `FrontFace::CW`, by the light view's basis in morph.wgsl's `self_view`); the
  other way round left a dotted speckle on every lit face. Check a new light view by a picture,
  not by reasoning about handedness.

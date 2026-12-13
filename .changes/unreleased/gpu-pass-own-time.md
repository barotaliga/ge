---
type: Fixed
title: Each pass's GPU time is its own on a tiled GPU
---

`PassTimer::ms` (and so every pass's `gpu_ms`) is the time a pass added past the passes before it,
not its raw span: on Apple's GPUs a pass starts its vertex work while earlier passes still shade, so
every pass after a heavy one read about as long as that one. `PassTimer::span_ms` keeps the raw span.

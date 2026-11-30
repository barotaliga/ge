---
title: A GPU may start a frame inside the submit's call, so place its lane from the hand-over
date: 2026-11-30
scope: engine/gpu/clock.hpp, engine/render/frame.hpp, games/fall_line/labs/gpu_load_lab.cpp
concepts: [gpu, clock, calibration, timestamp, submit, queue-time, load-monitor, lavapipe]
---

With the GPU's clock tied to the CPU's (`calibrate_clock`), the first `gpu-load` run found 11 of 20
frames whose first pass began BEFORE `FrameRecorder::submit_ns`, the steady clock read after
`queue.Submit` returned. That was not a bad offset: the driver (lavapipe here, any GPU in
principle) starts the work inside the submit's call. Measure a frame's queue time and check its
lane from `encoded_ns` (the commands recorded, before the finish and the submit), and keep the
calibration's own samples bracketing the submit from BEFORE it, which is why its offset is an
upper bound.

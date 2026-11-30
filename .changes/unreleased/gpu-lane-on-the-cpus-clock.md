---
type: Added
title: The load monitor's GPU lane sits where the GPU ran
---

`gpu/clock.hpp` ties the GPU's timestamp clock to the CPU's steady clock with a calibration submit. The `gpu-load` lab places each frame's passes by it, shows the queue's wait apart from the passes, and checks that every frame's GPU lane starts after its submit and ends before its wait (`gpu-clock-spread`, `gpu-clock-drift`, `gpu-queue-median`, `gpu-lane-outside`).

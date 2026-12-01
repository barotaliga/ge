---
type: Fixed
title: The vsync lag fix measures a frame by its own work
---

The vsync lag fix (`vid_vsync_lagfix`) takes a frame's cost as its CPU time to its submit plus its GPU work's span, from the frame's own timestamps, through the new `frame_cost`. It no longer needs the window to wait for its GPU after each present, which serialized the CPU and the GPU and halved a GPU-bound frame rate, and which counted the previous frame's queued work and the display's wait as the frame's (three to four times the frame on Metal). A window moves from `frame_done` to `frame_cost`; `frame_done` goes once none calls it.

---
type: Added
title: Temporal upscaling with fine detail held (r_scale_smooth 3)
---

`r_scale_smooth 3` rebuilds a picture drawn below the window's size over several frames, the way the open FSR 2 algorithm does: a Lanczos reconstruction, a depth history that drops what a moving object uncovered, and thin bright edges locked so they stay sharp. On Quake's first map at half size it keeps 15 to 21 % more fine detail than `r_scale_smooth 1`, on every adapter.

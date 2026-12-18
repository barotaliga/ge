---
type: Changed
title: Traced shadows at every pixel by default
---

`r_raytrace_half` now defaults to 0: on the M3 Max, tracing the moving lights' shadows at every pixel measured faster than the half-size pass (e1m1 at 1440p: 80 fps against 66) and looks the same. The half-size pass stays as an option.

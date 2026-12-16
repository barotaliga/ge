---
type: Changed
title: Ambient occlusion reads its far steps off a small depth chain
---

The ambient occlusion search reads each step longer than 4 pixels off a depth chain at a half, a quarter and an eighth of the render size (each texel the nearest surface under it), and rebuilds its point from a scale of the near plane's point instead of a matrix product, so its far loads stay in the cache. The look is unchanged within 49-56 dB.

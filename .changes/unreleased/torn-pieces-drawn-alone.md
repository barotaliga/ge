---
type: Changed
title: A torn body's pieces no longer draw the whole body each
---

With `r_gore` on, each piece of a torn Quake III body draws only its own part. It used to carry the
whole figure's mesh folded out of sight, which took about 0.3 ms of every frame in a busy match.

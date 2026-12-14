---
type: Changed
title: The aerial volume is made in a few steps, not a long chain
---

The aerial-perspective volume is made with one thread for each of a column's slices and a scan that adds them up from the eye outward, rather than one thread marching each column's 64 steps one after another. A view that moves every frame (a timedemo, a turning player) no longer waits on that chain, and a frame with nothing to remake leaves the sky's tables pass out entirely.

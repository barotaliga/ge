---
title: What steadies a camera is sampled at fixed ticks and weighed smoothly, never at times that slide with the picture
date: 2026-12-31
scope: engine/movie/moment.cpp, tests/movie_steady_test.cpp
concepts: [camera, shake, jitter, steady, wall, mean, respawn, second-difference]
---

A mean or a nearest over samples at `t + k * step` jumps whenever a sample slides over an edge (a
post, a leap): "any moment is a pure function" does not make it a smooth one. Ask at whole ticks and
let only the weights depend on `t` (`ticks`). Judge smoothness by the CHANGE of the step and of the
turn between pictures, times the square of the rate; a bound on the step alone passed while the
camera shook. Angles are unwound before a mean: the mean of two opposite directions turns over.

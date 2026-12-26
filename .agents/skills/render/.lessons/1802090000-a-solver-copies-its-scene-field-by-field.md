---
title: A new field of bake::Scene must reach every copy the solver makes of the scene
date: 2026-12-26
scope: engine/relight/solve.cpp, engine/bake/scene.hpp
concepts: [relight, bake-scene, sky-less-tree, holes, tree, copy]
---

`relight` builds two trees, and the one its lamps' rays walk comes from `without_sky`, which copies
the scene's faces one array at a time. The holes a ray should pass were in `Scene` and in the bake's
tests, and the lamp's shadow stayed a board's: the copy had left them out, with no error. After adding
a per-triangle or per-vertex array, grep `bake::Scene out` and hold it with a test of `build_field`,
not of `build_bvh` alone.

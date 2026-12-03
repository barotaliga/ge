---
title: A subsystem with no picture of its own gets one by asking it a question a pixel
date: 2026-12-02
scope: genres/brush/labs/collision_view.cpp, genres/brush/labs/bsp_lab.cpp
concepts: [lab, picture, collision, trace, query, height-map, rules]
---

Collision has nothing to draw, so the `bsp` lab draws it from its answers: one line a pixel from
a start's eye (shaded by the plane hit), a slice of where a box stands, and the height a box
lands at from each cell, coloured from the lowest landing to the highest (colouring by the map's
whole height left every floor one teal). A row a set of rules makes two games' rules on one map
comparable by eye, and the cell-by-cell difference is a metric. At 480 px a real map costs about
half a million traces a row: a minute on the debug preset, so the smoke flags keep 160 px.

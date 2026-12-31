---
title: Compare two looks with the things staged and by region before naming what is dark
date: 2026-12-04
scope: games/shooters_edge/client/world/world_materials.cpp, games/shooters_edge/games/q3/labs/gpu_se_q3_world_lab.cpp
concepts: [modern-look, classic-light, moving-lights, fx-lights-setting, things-lit, bare-frame, region-means, additive-over-lit-wall]
---

A burst that read darker in the modern look was first put down to the room. The bare frames of
both looks (nothing staged) were within 5% of each other; the staged ones differed where a
light of the game's fell: the frame's dynamic lights stand at a fifth by default, so the
game's lights went in at a quarter of the classic picture's. Measure each look bare and
staged, by region (the wall beside a light, a floor far from it, the burst itself), before
saying which part is dark. The game's blob is whole near its middle and gone half way to its
radius, so a straight-line light of the same radius floods the room: halve its reach when
raising its strength. An additive stage adds less over a lit wall in a frame that adds light
than in one that adds display values; no one gain mends that.

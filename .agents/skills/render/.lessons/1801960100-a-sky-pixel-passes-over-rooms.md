---
title: A sky pixel's ray runs on through the rooms behind the sky face
date: 2026-12-23
scope: engine/render/living_fog_gather.wgsl, engine/relight/air.cpp
concepts: [fog, sky, volume, froxel, classic-map]
---

A map's sky is a face with rock and other rooms behind it, and a froxel volume knows nothing of
depth, so light gathered to the end of a sky pixel's ray shows brown and black patches of the rooms it
crosses. Gather the sky's own slice apart: once the ray has been in the open and meets rock, all
beyond is the sky's light. Judge outdoor views from a place inside the world (ask `build_air` which cells
see the sky); a camera guessed above the roof shows faults no player can see.

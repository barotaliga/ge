---
title: Before adding casters to a frame, ask what light there is to cast them from
date: 2026-12-04
scope: games/shooters_edge/client/world_draw.cpp, games/shooters_edge/q3/client/q3_things.cpp
concepts: [shadow-casters, measured-before-kept, no-lights-in-map, props, mover-model, numbered-models]
---

A version 46 map holds no light entities, so the modern frame's caster lights and shadow maps have
nothing to cast a figure's shadow from: handing the figures' triangles to the casters changed no
pixel on three maps at two quality levels, and the code was left out. Measure a new input to a
pass by the frame's difference before keeping it. A model that rides a mover is named by a number
in the game's own list, so the things' reader takes that list (`ThingsRead::models`) and reads
each model once by its number; the lab passes the list its rules made.

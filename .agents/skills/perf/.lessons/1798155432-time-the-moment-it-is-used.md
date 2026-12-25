---
title: Time an effect at the moment it is used, not only at rest
date: 2026-12-24
scope: engine/water/standing_field.cpp
concepts: [cpu, hitch, tables, polar, water, splash]
---

The teleporter water was timed with a player looking at it (1 ms a frame). Walking through it, what it is
for, took 9 ms: three crowns as wide as the sheet, a sine and an exponential a cell each. Bench the rest,
the approach and the event, and read the 95th percentile of the event's frames. A shape that is f(distance)
times g(direction) is two small tables made once a frame; the place on the square `y / (|x| + |y|)` stands
in for the arctangent, so a cell needs a root, a division and lookups.

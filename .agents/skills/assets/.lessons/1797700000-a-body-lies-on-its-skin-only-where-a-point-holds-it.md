---
title: A limp body lies on its skin only where a ball holds it; cover bulges with skin balls, not bigger joints
date: 2026-12-19
scope: engine/ragdoll/body.cpp, engine/ragdoll/derive.cpp
concepts: [ragdoll, skin, sink, floor, contacts, probes, end-balls, fins, derive, fit]
---

The world meets only the body's points: the balls at the joints and the two fins of each bone.
Between a bone's end balls nothing holds the skin, so anything wider than the girth (a flat chest,
a fist round a gun) lies through the floor; the derived Quake soldier sank 7.5 cm and the gunner
5.5 cm, and folds had nothing to do with it. Growing the joint balls rolls the body or floats it on
the thin side. What works: extra points in the bone's own shape (`add_probes`, shape matching keeps
them rigid), each touching the skin from inside at the farthest bulge, half as wide as the bulge is
far from the axis, with a token mass so the bone swings as before. Measure the sink as the deepest
skin vertex under the box world's floor at rest, on the games' own frame dumps
(the GPL side writes them) dropped from a few heights, and print which bone and where
along it (`t`) the deepest vertex sits: mid-span means the fins, past the end means a capped end.

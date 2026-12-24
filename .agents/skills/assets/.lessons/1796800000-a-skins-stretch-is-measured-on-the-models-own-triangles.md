---
title: A skin's stretch is measured on the model's own triangles, in the order the game split them
date: 2026-12-10
scope: engine/ragdoll/hide.cpp
concepts: [ragdoll, skin, bind, stretch, seam-split, triangles, geodesic]
---

A classic model's mesh as a game draws it is not the file's vertex list: the seam split makes a
new vertex for each (vertex, back-of-the-seam) pair in the order the triangles first name it, so a
measure that pairs the file's triangles with the drawn vertices by index pairs strangers (mean
"edge" 0.6 m against 0.13 m for the true ones) and its numbers are noise. Check a mapping by the
mean edge length against random pairs before trusting a stretch. And nearness is measured ALONG the
skin (Dijkstra over the edges, cut off at the radius), never through the air: by straight-line
distance a chest's flank goes to the arm hanging beside it.

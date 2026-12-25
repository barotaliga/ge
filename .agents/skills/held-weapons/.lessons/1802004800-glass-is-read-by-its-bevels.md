---
title: Glass is read by its bevels: a model without any needs strips along its edges
date: 2026-12-25
scope: games/shooters_edge/q3/client
concepts: [glass, cloak, invisibility, bevel, edge-strips, normals]
---

The cloaked look lights a thin line where the normal turns within a few pixels INSIDE a triangle. Our guns have bevels;
a classic game's flat, smooth-shaded ones have none and were gone on a dark floor. `q3_edge_strips` lays a narrow
rounded strip over each edge of 35 degrees or more. Judge the look on a dark floor, not in front of a lamp.

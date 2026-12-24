---
title: A thin shell tears when it is cut down to its triangle budget; model it solid
date: 2026-12-24
scope: games/shooters_edge/content/models
concepts: [decimation, distance-field, helmet, thin-shell, triangle-budget]
---

Things carved from distance fields are meshed fine and then cut down to a budget. A wall thinner than about two
triangles' edge at the final count tears: the helmet of `spoils` (a hollow bowl and a thin brim) came out with holes,
while every solid thing beside it was whole. The cure was in the shape: a solid crown, a brim twice as thick, and
3600 triangles in place of 2400. Look at each thing alone at the final count before the paint is baked (half an
hour a set), from below too.

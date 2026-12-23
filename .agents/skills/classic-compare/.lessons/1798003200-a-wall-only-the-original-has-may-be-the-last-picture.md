---
title: A wall only the original has may be its last picture, not a wall
date: 2026-12-23
scope: games/shooters_edge/labs/
concepts: [map-tour, holes, clear-frame, stale-pixels, black-gaps, undrawn]
---

Strips of stone in the original where ours was black looked like surfaces we dropped. They were the
spot before's pixels: the original never clears its frame. Two cheap proofs before any renderer is
opened: compare the gap's pixels with the previous spot's picture, and trace the pixel's ray through
the map file's own triangles (no hit, no surface to lose).

---
title: A quality row that acts only in one light makes two levels the same picture
date: 2026-12-24
scope: games/shooters_edge/menu/quality.cpp, games/shooters_edge/classic/app/look.cpp, kits/brush/app/bsp_living.cpp
concepts: [quality-ladder, r-quality, living-light, painted-light, r-ao, r-shadows-lights, dead-row, picture-diff]
---

`living_options` turns the painted light's passes off, so once the lamps' own light became the modern
look's default, five rows of the table (`r_ao`, `r_shadows_live_quality`, `r_shadows_moving`,
`r_fill_shadows`, `r_shadows_lights`) changed no pixel, and whole levels looked alike with every test
green. When a feature replaces another, follow each row of the table to what reads it, and difference
the pictures of neighbouring levels on one view that has figures, water and a window. FSR 2 at half
size is not a cheap step either: it costs nearly what the full size does.

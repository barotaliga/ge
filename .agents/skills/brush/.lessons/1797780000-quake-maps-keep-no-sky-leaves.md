---
title: Quake's maps keep no sky leaves either; march with sky_faces to find the sky
date: 2026-12-20
scope: kits/brush/survey.cpp, kits/brush/labs/gpu_bsp_auto.cpp
concepts: [sky, leaf-cell, march, sky-faces, moon-view, v29, palette, pak]
---

A version 29 map's compiler folds its sky brushes into the solid: dm3's leaves are only empty, water and the one solid leaf, with no sky leaf (-6) at all. So `march` reads every ray to the sky as a wall unless it is asked to read sky faces (`march(..., sky_faces=true)`), as the 38 and 46 families always do. The flag defaults to off so the callers and digests that read the old answer keep it.

The lab's `--pak` takes one pack. Quake's pak1 has no `gfx/palette.lmp`, so a run of e2–e4 from it alone draws grey textures and picks an "ash" sky. Run e1 maps from pak0 for pictures in colour.

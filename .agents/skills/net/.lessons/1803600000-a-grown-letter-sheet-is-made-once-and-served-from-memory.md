---
title: Work a page's picture out once on the hub's worker, keep it on disk, and serve the packed file from memory
date: 2026-12-30
scope: engine/hub/smooth.cpp
concepts: [hub, letters, stills, png]
---

Growing one letter sheet takes about 35 s in a debug build, and encoding it as a PNG close to a second
a request. So the stills worker makes it once, keeps it under `<stills>/letters/`, and the answer hands
out the file already packed. Each glyph needs its own rim in the grown sheet: without one, a small size
samples the neighbour and draws specks. Zero the colour where the sheet is clear, or the file doubles.

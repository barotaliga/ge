---
title: A filtered letter sheet needs a rim round each cell, and its PNG is packed once, not a request
date: 2026-12-30
scope: engine/hub/fine_sheet.cpp
concepts: [hub, letters, stills, png]
---

A page draws a glyph smaller than its cell, and the browser's filter then reads the neighbouring cell:
specks beside every letter until each cell got a rim of its own edge (`GameSkin::pitch`). Packing the
sheet takes close to a second in a debug build, so the file is kept in memory. Zero the colour where
the sheet is clear, or the file doubles. The hub never draws letters itself: a finer sheet is the
game's to make (`HubStills::fine_skin`), so there is one upscaler and one look.

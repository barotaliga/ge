---
title: A strip cell never clips its text, and a glyph sheet's letters are twice a charset's width
date: 2026-12-30
scope: games/shooters_edge/hud
concepts: [strip, cell, glyph-sheet, count, overlap, text-width, density]
---

`engine/hud` sets a strip's text against its cell and lets it run out over the neighbour. A cell
sized for the free set's charset (half as wide as high) is too narrow for a pack's sheet (as wide as
high), and the layout check sees only the element's box. Size the cell by `text-width` in the face
it is drawn in, and test with a set that has `glyphs`. A figure drawn between two screen pixels also
takes a line of the cell over it in the sheet: draw from a copy with the other cells cleared
(`HudArt::figures`).

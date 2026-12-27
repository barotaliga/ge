---
title: Another game's glyph sheet has other things in Quake's gold figure cells
date: 2026-12-27
scope: games/shooters_edge/client
concepts: [glyph-sheet, cr-menu, conchars, gold-figures, remix]
---

Letters sit in the same cells of every classic sheet; cells 0 to 31 and 128 to 159 do not. Quake
writes its bar's counts with cells 18 to 27, where Quake II has its text field's frame. A swapped
sheet goes through `keep_figures`, words are drawn with `ClassicPen::text` (`text_sheet()`), and only
a page's own pieces with `ClassicPen::glyph`. Look at the bar, not only the menu, after a swap.

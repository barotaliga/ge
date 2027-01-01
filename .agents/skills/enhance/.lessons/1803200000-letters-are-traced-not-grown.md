---
title: Letters are traced from the pack's own, never grown
scope: games/shooters_edge/classic/letters_traced.cpp
concepts: [letters, glyph-sheet, conchars, plates, filter-bleed, density]
date: 2026-12-26
---
The texture grower reads a letter as a painted surface: its sides wobble, its corners go, and specks
stand round it. A new picture that is letters or numbers goes in `lettering_of` (pictures.cpp).
An enhanced sheet is drawn filtered, so half a pixel of the next cell shows at a cell's side: the
tracer keeps a glyph's rim clear. Whatever cuts a sheet by its ink cuts the pack's own and
then swaps in the copy: the copy's soft sides would move the cuts.
A step of one texel is a slope or a stroke's square end; what tells them apart is the side it stands
out from (longer than the end: a stem, not a bend). Judge a change of these rules on every glyph of
both sheets and the numbers, before beside after: a rule that mends a p can break a comma or a K.

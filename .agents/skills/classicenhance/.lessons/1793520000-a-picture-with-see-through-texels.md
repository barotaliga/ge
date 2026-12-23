---
title: A picture with see-through texels is drawn with its colours spread, its sides ended and its cells apart
date: 2026-12-23
scope: games/shooters_edge/classicenhance/pictures.cpp
concepts: [pictures, alpha, bleed, glyph-sheet, conchars, upscale, wrap, density, hud, menu]
---

A 2D picture drawn large as if it were a wall pulls the see-through index's colour (magenta, or black
in the font sheet) into every edge and wraps the left edge into the right. The grower does both right
when told (`PictureOptions::cut`, no tiling, `drawn` for a drawing without grain); what is left to us
is the font sheet: glyphs that fill their cell reach into the next one, so its cells are set four
texels apart, the sheet drawn whole, and each cell cut out again.
On the reading side, keep the classic sizes in ART pixels and carry a density (pixels a classic
pixel): `HudArt::density`, `ClassicArt::density`, and every width in the views through `width_of`.

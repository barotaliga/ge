---
title: An effect's palette number belongs to the game the effect is of
date: 2026-12-24
scope: games/shooters_edge/client/both_palettes.hpp
concepts: [palette, remix, specks, first_shades, second_shades, step_classic]
---

An effect of one paletted game drawn under another's rules must name whose palette its numbers are: `first_shades(s)`
(Quake's) or `second_shades(s)` (Quake II's), never `FxState::palette`. The classic specks are painted a second time each
frame by `step_classic`, from `WorldRead::speck_palette`: fixing only the birth's tint changes nothing on the screen.

---
type: Changed
title: Quake reads the console's glyph escapes, so nQuake's welcome draws as meant
---

Quake and QuakeWorld set `con_escapes 1` by default: in echo and chat, `^x` draws the glyph sheet's second-set letter, `$0` to `$9` the gold digits and `$xHH` any cell. nQuake's welcome message uses them for its highlighted words and padding.

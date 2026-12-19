---
type: Added
title: Text markup in the console, chat and HUD text
---

`engine/console/markup.hpp` reads two kinds of markup with one parser. Glyph escapes turn typed text into glyph sheet cells when `echo` or a chat command takes it in (with `con_escapes 1`): `^c` for a letter in the sheet's second set, `$0` to `$9` for the gold digits, `$xHH` for any cell, and the lamps, bars and marks. Colour codes stay in the text and colour it wherever it is drawn: `&cRGB` and `&r` (under `con_colorcodes`), beside the older `^0` to `^9`, taking no room in the console's lines, notify lines, centre prints and the HUD's draw strings. `ui::draw_marked` and `hud::draw_marked_shadowed` draw such text for a game.

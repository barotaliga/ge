Status: done
Milestone: **A game's menu files read and drawn**: the menu language every game of this generation ships its HUD and menus in, read once in the kit, its fonts and what each menu puts on the screen
Exit: `read_menu_list` and `read_menu` with the games' own words in a table (`MenuWords`); `draw_menu` and `draw_menus` as an ordered list of `MenuPiece`; `open_menu_fonts`, `menu_letters`; no game's word, number or name built in
Labs: gen3-menu

**Built (2026-12-22).** `kits/gen3/menu_file` reads a list file and its menus into plain data (a
`MenuSet`: the fonts and colours all share, menus, items, scripts as text) and says every fault by
file and line. The words are tables a game adds rows to, by the same walk as the kit's own.
`menu_font` reads the shipped font sheets and lays a text out as boxes of letters. `menu_draw` turns
a menu into pieces on the 640 x 480 field (fills, pictures, texts, films, models, and the game's
own pieces by number, each with the colour, range and fade worked out) from what the game answers
through `MenuFrame`: a setting, a value, what the player holds, a list's rows. A HUD needs only
these two. What the two halves of a game do differently (which font a size takes, text past an
edge, the opacity of the HUD) are fields of `MenuFonts` and `MenuFrame`.

Next: M77am.

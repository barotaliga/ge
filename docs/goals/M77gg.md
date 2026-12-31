Status: done
Milestone: **Return to Castle Wolfenstein's module lends its weapons and items**: classic remix's `cr_items rtcw` plays Quake with its weapons, ammunition, armour and health at its own numbers
Exit: with both full games installed, `cr_enabled 1; cr_items rtcw` in Quake gives all eight weapons, the boxes, the armours and the healths, each number held to the module's own tables by a test
Labs: `se-client --remix-items=1`

Done 2026-12-23. The module's row (`games/rtcw/server/rtcw_module.cpp`) lends `rtcw_lent()` (`games/rtcw/server/rtcw_lent.hpp`),
filled from single player's tables: the arms `knife`, `luger`, `mp40`, `fg42`, `venom`, `grenade`, `panzerfaust`, `tesla`,
`flamethrower`; the ammunition `9mm`, `7.92mm`, `grenades`, `cells`; the armour `helmet`, `flak_jacket`; the health
`health_small`, `health_medium`, `health_large`. `tests/rtcw_lent_test.cpp` holds each number to its table.

What a row cannot say is settled in the header: the pace and the spread are the trigger held (the spread is the one the
`gun-range-rtcw` lab measures), amounts are the middling skill's, the tesla keeps both its rates, and the flamethrower
takes what a match's fire takes. Two things come of sharing Quake's four ammunitions: the minigun draws on the 7.92 mm
rounds (200 at most, where its own belt is 1000), and the rocket on the grenades' limit.

The lightning gun's place still takes the Tesla gun (`kArcSlotTakes`, `profiles/lent_remix.hpp`); the flamethrower is lent
too, so the other choice is that one word.

Checked in the window's lab (`se-client --remix-items=1`) with the real packs over Quake's free episode. A live
server refuses remix on that episode (it takes the full game), so a match on one is still to be looked at where both full
games are installed.

Each arm, ammunition, armour and health also carries `title` (the item table's name, for the pickup words, the bar and
the death lines) and `icon` (its picture's file, for the bars). A box of rounds shows
the picture its weapon shows them by. The packs hold none of the armour and the large health, whatever the table
names; those rows are empty, and the played game's own stay (M77gh).

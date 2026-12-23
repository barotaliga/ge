Status: open
Milestone: **Return to Castle Wolfenstein's module lends its weapons and items**: classic remix's `cr_items rtcw` plays Quake with its weapons, ammunition, armour and health at its own numbers
Exit: with both full games installed, `cr_enabled 1; cr_items rtcw` in Quake gives all eight weapons, the boxes, the armours and the healths, each number held to the module's own tables by a test
Labs: `se-client --remix-items=1`

A session under version 3 of the licence, in the game's own folder. It sets `GameModule::lends_things` to a
static `ge::classic::LentThings` (`classic/lent_things.hpp`) made from the module's tables, using these names
(`profiles/lent_remix.hpp` looks them up): arms `knife`, `luger`, `mp40`, `fg42`, `venom`, `grenade`,
`panzerfaust`, `tesla`, `flamethrower`; ammunition `9mm`, `7.92mm`, `grenades`, `cells`; armour `helmet`, `flak_jacket`; health
`health_small`, `health_medium`, `health_large`. `labs/lent_sample.hpp` is a filled-in example with the packs' file
names and made-up numbers; the lab stops using it once the module lends its own.

Each arm, ammunition, armour and health also carries `title` (its name as a player reads it, for the pickup words,
the weapon bar and the death lines) and `icon` (its picture's file in the packs, for the bars); empty, the played
game's own stays (M77gh). `sv_wear rtcw` in Quake II and Quake III Arena reads the same record.

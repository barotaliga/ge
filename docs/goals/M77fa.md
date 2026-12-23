Status: open
Milestone: **Pictures stored from the top are drawn as the third generation's games drew them**: a `.tga` whose header says its first row is the top one is read as if it were the bottom one, for the games that did so
Exit: Return to Castle Wolfenstein's mp_assault, mp_destruction and mp_sub show their clouds as the original does (`se-rtcw-world`, every view of `match-views.txt` on them over 99% within 4 levels); a picture of another game's, and one an enhanced pack brings, reads as before
Labs: `se-rtcw-world`

For a clean session (`engine/assets/tga` and `games/shooters_edge/classic/content/open` are not this
game's licence). What was seen: the original pays no heed to the header's from-the-top bit (0x20 of
its last byte) and shows such a picture upside down. `decode_tga` honours the bit, which is right for
every picture made since, so the games' own packs need a choice at `open_picture` (a word of the
content row's, or of the material rules'), not another decoder. In this game's packs ten pictures
have the bit, all in its match pack: `textures/skies/dimclouds2-jpw.tga`, the only one on a map, and
nine small ones of the HUD's and the menus' (crosshairs, weapon pictures); check those against the
original too. Whether Quake III Arena's packs hold any is not looked at.

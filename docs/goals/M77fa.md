Status: done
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

**Done (2026-12-23).** `assets::decode_tga` takes how the rows lie (`TgaRows`: as the header says, or
from the bottom whatever it says), and a game's content row states which (`tga_from_bottom`,
`classic/content/profile.hpp`); `open_picture` and everything over it follow. Only Return to Castle
Wolfenstein's row sets it.

- **Scores**, the 24 views of the three maps, within 4 levels: every one over 99.1%, 22 of them over
  99.9%. The two under are mp_destruction-1 (99.6%) and mp_destruction-8 (99.2%). With the picture the
  other way up, mp_assault-5, -7 and -8 were at 90.7%, 91.2% and 90.5%.
- **The nine HUD pictures**: the original shows one of them (`gfx/2d/mp401.tga`, drawn in the
  crosshair's place by a script of our own) upside down as well, so the rule is of every `.tga` and
  not of skies. They are a joke status bar's and four plain 2 x 2 crosshairs.
- **Enhanced packs**: the enhanced copies are read as they are; the textures' stage of this game has
  a new key, so a set made before is made again the next time the stage runs.
- **Quake III Arena** is not known: its packs were not at hand. Its row reads by the header, as
  before; setting `tga_from_bottom` there is the whole change should its original do the same.

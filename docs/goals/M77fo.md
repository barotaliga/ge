Status: done
Milestone: **Lamps that glow in Quake, Quake II and Quake III Arena**: tried, and taken out on the owner's word; these games are lit by their modern look
Exit: none of the three games has a setting for the lamp glows or includes the shared part; the shared part and its use in Return to Castle Wolfenstein stay
Labs: `se-client` views on `e1m1`, `e1m3` and `demo1`: the pictures are the ones from before the glows

The older games' side of M77cw. The three games had the glows behind `r_lamp_glows`, off by default, for
a day (PR 3354). The owner wants no lifted feature in a game before saying yes to it there, and said no to
this one: the modern look is these games' better picture (2026-12-23). The setting, the search for a
map's lamps and the draw are out again.

**What stays**: `engine/render/glows.hpp` with its test and its `gpu-glows` lab, and Return to Castle
Wolfenstein's glows (M77fk). What the games had before stays too: a map's own flares (`r_flares`) and Quake
III Arena's own.

**If they are ever wanted**, PR 3354 holds a working version for all three games.

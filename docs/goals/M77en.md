Status: done
Milestone: **An objective's carrier is marked for all to see**: a picture over the head of whoever carries a flag, a document or a bomb, turned to each other player's eye, hidden by walls, lower as he crouches and not shown to himself
Exit: it lives in `games/shooters_edge/client` with a test and a lab; a game gives the picture, its size and height, and who carries; Return to Castle Wolfenstein's signs and documents use it; at least one other team mode offers it as a setting, off in classic mode
Labs: a picture lab of a carrier from two sides, standing and crouched

**Why (2026-12-22).** Flags on a back are hard to see in the older games' dark halls. The same drawing
serves voice calls, a typing player and a lost connection (`rtcw_signs`).

The behaviour is built in `games/shooters_edge/rtcw/client`, which is GPL-3.0-or-later. A session that
has not read that directory builds it anew from this row and the clean room's answers (`lift`).

**Done (2026-12-23), in our own design from this row.** A game names its carriers in its
`ClientModule::carriers`: the effect bit that says who carries, the picture, its size and the gap over
his head (`CarrierMark`, `games/shooters_edge/client/signs.hpp`). `place_signs` hangs it over the figure
drawn, lower when his box is, never over the viewer, and the sprite pass hides it behind walls.
`r_carrier_mark` (`classic/sign_switches.hpp`, which each game offers in its own layer or not) turns it on in Quake's, QuakeWorld's and Quake II's capture the flag, and in Quake
III Arena's (each side's own banner, `q3/client/q3_things_meshes.cpp`); it is off by default and held off
in classic mode. The lab is `se-signs`: both carriers from the front and from behind, standing and
crouched.

Left: Return to Castle Wolfenstein's signs and documents drawn by it, row M77fg, which needs a
session that may write that module.

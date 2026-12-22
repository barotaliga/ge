Status: open
Milestone: **Every game's guns measured on one range**: a lab that fires each gun of a game at a far wall and says its rounds, rate, spread and what one takes from a body
Exit: a range in `genres/shooter` takes a game's guns and its step as callbacks; Quake, Quake II, Quake III Arena and Return to Castle Wolfenstein each have their table, with the original's numbers beside it
Labs: `gun-range`, one part a game

**Why.** The range found that every gun of Return to Castle Wolfenstein sprayed twice too wide, which
tests of single functions had not. The other games' guns were never held to their originals this way.

**What there is.** `games/shooters_edge/rtcw/labs/rtcw_weapons_lab.cpp` (GPL-3.0-or-later: the range
is written anew, from this row).

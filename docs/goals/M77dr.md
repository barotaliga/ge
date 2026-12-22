Status: open
Milestone: **Rounds that meet players where the shooter saw them, for every classic game**: the places every body had over the last half second, and a sweep against them, in the shooter genre, so Quake, QuakeWorld, Quake II and Quake III Arena servers can offer lag compensation too
Exit: a keeper of past places and a sweep over them in `genres/shooter`, over the world's trace the game hands in; each classic game's server has it as one setting, off by default; Return to Castle Wolfenstein's match runs on it
Labs: `se-rtcw-match` (unchanged), a lab of its own: hits at 0, 100 and 200 ms with it off and on

What it does, in plain words. Each frame the server keeps where every body stands, with its box, for
half a second. A shot names the moment its shooter saw; a moment between two frames is as far between
their places. The shot is swept with everyone else put back to then. Whoever it meets is hit only
when a line from the gun to where they are now is clear too, so nobody is hit behind the wall they
have since reached; otherwise the shot is swept again with everyone where they are. A body that
teleports, dies or comes back loses its past.

The engine already has a rewind for its own replication (`engine/net/replicate.hpp`): look there
first, and share what the two have in common. Today's use: `rtcw/server/rtcw_match_past`, whose
licence is version 3, so the shared one is written by a clean session from this page.

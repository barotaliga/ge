Status: done
Milestone: **Return to Castle Wolfenstein's lag compensation on the shared one**: its match keeps past places and sweeps a shot with the shooter genre's keeper, as Quake, Quake II and Quake III Arena do
Exit: `games/rtcw/server/rtcw_match_past` holds only what the game hands in; the history, the moment and the two sweeps come from `genres/shooter/antilag.hpp`; the match plays as before
Labs: `se-rtcw-match` (unchanged)

**Built (2026-12-23).** `games/rtcw/server/rtcw_match_past` hands in the bodies by slot, the moment a
command names (at most half a second back) and its own line to where somebody is now; the rest is
`genres/shooter/antilag.hpp`. The setting is `g_antilag`, which its players' programs and browsers
read, and `sv_antilag` is another name for it.

What is not quite as before: a body between two kept places has the box of the earlier one (it was
blended); a moment since the last frame meets everyone where they are now; a step no run could take
drops a body's past by itself.

Next: a lab of its hits by ping, as `antilag-q3` is, when somebody needs the numbers.

Status: open
Milestone: **Return to Castle Wolfenstein's lag compensation on the shared one**: its match keeps past places and sweeps a shot with the shooter genre's keeper, as Quake, Quake II and Quake III Arena do
Exit: `rtcw/server/rtcw_match_past` holds only what the game hands in; the history, the moment and the two sweeps come from `genres/shooter/antilag.hpp`; the match plays as before
Labs: `se-rtcw-match` (unchanged)

For a session on the GPL-3.0-or-later side: the shared half is version 2 or later and is not touched
from here except to add what every game would use.

**What the game hands in** (`genres/shooter/antilag.hpp`):

- its bodies, by slot: `count()`, `meets(slot)` (alive and in the world), `at(slot)` (the place and
  box now) and `put(slot, place)` (moved and linked again);
- each server frame, `antilag_record(history, slot, time_s, origin, mins, maxs)` for everyone alive,
  and `antilag_clear(history, slot)` for one who dies, comes back or is teleported (a step no run
  could take also starts his history afresh);
- a shot, `antilag_shot(bodies, shooter, then, sweep, met, clear)`: `then(slot, place)` is
  `antilag_past` at the moment the command names (`antilag_target` with `exact`, and the half second
  as `max_back`), `sweep()` the game's own trace, `met(trace)` the slot it ended on, `clear(slot)` a
  line from the gun to where he is now (`antilag_seen_at` gives the points to try).

`games/shooters_edge/q3/server/q3_antilag.{hpp,cpp}` and `q3_shot_trace` in `q3_weapons.cpp` are the
nearest pattern; `antilag-q3` is the lab to copy for its numbers. The setting keeps the game's own
name with `sv_antilag` as every game's (the `variables` skill). Take care of one difference: the
history keeps its newest 128 samples, more than half a second at any server rate up to 250.

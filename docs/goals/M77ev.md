Status: done
Milestone: **Return to Castle Wolfenstein's flamethrower on the shared stream**: its fire flown by the shooter module's law with its own numbers handed in
Exit: `games/shooters_edge/games/rtcw/` holds the fire's numbers and what a touch does, and no flight of its own; `rtcw-weapons` and the weapon's tests read what they read before, or the change is explained here
Labs: `rtcw-weapons`, `flame-stream`

**Built (2026-12-23).** `games/rtcw/defs/rtcw_fire.cpp` is the numbers: a `FlameLaw` for the campaign and
one for a match (the two measured sets `tests/shooter_flame_stream_test.cpp` flies), the pilot flame's
law, and whether water puts it out. `RtcwFire` is the shared `FlameStream` with them;
`rtcw_fire_step` feeds the open nozzles and passes a nozzle over whose mouth is in a wall.
`games/rtcw/client/rtcw_flames.cpp` draws the stream's jets and flames, and `games/rtcw/server/rtcw_game_fires.cpp`
reads whom it touches through `flame_reach.hpp`. The zombies' breath and the fires a level burns with
are no stream and stay as they were.

**The match server's own fire is on it too.** Its coarser puffs (`rtcw_match_flames.cpp`) fly by
`fly_flame` under a law that slows and swells them as the server's frame did: 1200 units a second at the
nozzle, 2400 a second lost from the first frame on, 200 a second wider. Whom a puff finds and what the
burning costs are the module's, as before.

**What changed.** A flame's turn on the screen comes from when it was lit, not from a die thrown for
each, so a flame drawn is not the same picture as before; the fire's place, reach and width are.
`rtcw-weapons` reads the same line for line (its digest too), and every check of the fire's tests is the
one it was. By the shared law's design the drag is worked out smoothly over a step, every flame is swept
every step, and births are even at any frame rate.

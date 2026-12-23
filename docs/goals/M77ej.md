Status: open
Milestone: **A flamethrower any shooter can have**: a stream of fire that slows, swells, piles up at walls and heats whom it reaches, the same for the server that judges it and the client that draws it
Exit: `genres/shooter` holds the stream and whom it reaches; Return to Castle Wolfenstein plays on it with its numbers handed in and its tests unchanged; one other game (Shooter's Edge or a Quake remix) fires one
Labs: `rtcw-weapons`, and a lab of the stream's own in `genres/shooter`

**What there is.** `games/shooters_edge/rtcw/defs/rtcw_fire.hpp`: nozzles in, licks out, a sweep
callback for the world, no picture and no game state. `server/rtcw_game_fires.cpp` finds whom a lick
reaches. Both are GPL-3.0-or-later and written by a session that read the game's source, so they cross
to `genres/shooter` through the clean room, never moved.

This row is the stream's rules: where the fire goes and whom it reaches. How thrown fire looks is M77cx.

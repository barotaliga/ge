Status: open
Milestone: **Return to Castle Wolfenstein's flamethrower on the shared stream**: its fire flown by the shooter module's law with its own numbers handed in
Exit: `games/shooters_edge/rtcw/` holds the fire's numbers and what a touch does, and no flight of its own; `rtcw-weapons` and the weapon's tests read what they read before, or the change is explained here
Labs: `rtcw-weapons`, `flame-stream`

For a session on the GPL-3.0-or-later side. `genres/shooter/flame_stream.hpp` and
`flame_reach.hpp` (M77ej) hold the stream; `tests/shooter_flame_stream_test.cpp` already flies both
measured sets of the campaign's fire within 5 units of their tables, so its two `FlameLaw`s there
are where to start.

**What differs from the game's own, by design.** The drag is worked out smoothly over a step, not in
lumps; every flame is swept every step; births are even at any frame rate; a nozzle let go is known
by a step that does not feed it. The idle flame at the nozzle is a nozzle with a law of its own
(`rise`).

**What it does not cover.** The multiplayer match's server has a second, coarser fire of its own,
puffs that lose speed and grow by the server's frame. Either it gets a law whose drag and swell give
the same reach and width by the same time, or it stays in the game's module.

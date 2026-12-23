Status: done
Milestone: **A flamethrower any shooter can have**: a stream of fire that slows, swells, piles up at walls and heats whom it reaches, the same for the server that judges it and the client that draws it
Exit: `genres/shooter` holds the stream and whom it reaches, with a game's numbers handed in
Labs: `flame-stream`

**What there is.**
- `genres/shooter/flame_stream.hpp`: a nozzle told once a step, flames lit evenly along its run, one
  law for how they slow, swell and turn at walls, worked out exactly over any step, so 20 steps a
  second and 144 throw one jet. `flame_reach.hpp`: whom a flame has hold of, the pace of its touches,
  the heat that sets a body alight. Written from the clean room's answers
  (`docs/clean-room/shooter-flame-stream/`), whose measured flights are the test's tables.
- No older game has it: Quake had one behind a server setting for a day, and it was taken out again
  (2026-12-23) because the owner does not want it there. Ask before giving it to a game.

**Split off.** Return to Castle Wolfenstein's own move onto it is M77ev: its code is
GPL-3.0-or-later, and this row's session could write only below that. How thrown fire looks is M77cx.

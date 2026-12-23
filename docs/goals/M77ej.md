Status: done
Milestone: **A flamethrower any shooter can have**: a stream of fire that slows, swells, piles up at walls and heats whom it reaches, the same for the server that judges it and the client that draws it
Exit: `genres/shooter` holds the stream and whom it reaches, with a game's numbers handed in; one game (Quake, `sv_flamethrower`) fires one
Labs: `flame-stream`, `se-weapon-fx`

**What there is.**
- `genres/shooter/flame_stream.hpp`: a nozzle told once a step, flames lit evenly along its run, one
  law for how they slow, swell and turn at walls, worked out exactly over any step, so 20 steps a
  second and 144 throw one jet. `flame_reach.hpp`: whom a flame has hold of, the pace of its touches,
  the heat that sets a body alight. Written from the clean room's answers
  (`docs/clean-room/shooter-flame-stream/`), whose measured flights are the test's tables.
- Quake: `sv_flamethrower 1` puts one in the lightning gun's slot (`docs/servers.md`). The rules fly a
  sparse stream as entities; the client throws a dense one from the nozzles it is told.

**Split off.** Return to Castle Wolfenstein's own move onto it is M77ev: its code is
GPL-3.0-or-later, and this row's session could write only below that. How thrown fire looks is M77cx:
the drawing here is one glow a flame.

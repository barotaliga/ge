Status: done
Milestone: **Staging a level from the lab's command line, for any classic game**: one lab that plays a served level for some seconds and takes a picture at a spot, with options that set a body on fire, make it fire a weapon, break or use the things near the spot and hang signs, over a small set of hooks each game's module answers
Exit: it lives in `games/shooters_edge/labs` with its test and lab; the games already in use it or name why not; Return to Castle Wolfenstein's module keeps only its numbers and names
Labs: `se-stage`

`labs se-stage --game=<id> --basedir=<packs> --map=<name> --at=… --body=…` with `--burn`, `--weapon`
and `--fire`, `--use`, `--break`, `--sign`, `--server` and `--moments` (`game-pictures` skill). The level
is the game's own server, every player the window's own client joined over the simulated network, and
the picture is the camera's recording drawn, so what is seen went over the wire. With no packs it
plays every game's own small level and holds the numbers: the smoke run, and the lab's test.

A game answers one row of hooks (`labs/stage_hooks.hpp`) in one file, `games/<id>/labs/stage_hooks_<id>.cpp`:
place, burn, give, use or break what is near, and the small level.

Who uses it:

- Quake (QuakeWorld with it), Quake II and Quake III Arena: hooked up. Quake III Arena drew no flames
  on a burning body in any way before; it does now, a flamethrower's victim from another game too.
- Their older labs stay as they are, for these reasons: `se-signs` holds where a sign hangs against a
  figure made by hand, with no server; `se-client` pictures an empty spot and needs no players, so it
  is faster; the remix labs score a pairing, not a place.
- Return to Castle Wolfenstein: hooked up (`games/rtcw/labs/stage_hooks_rtcw.cpp`): a match, or a level of the
  campaign played as one with `--server="g_gametype 5"`. Its own lab (`se-rtcw-level`) stays for the
  campaign itself: its characters, scripts and cutscenes, with no player joined.

**Why (2026-12-22).** The Wolfenstein module's lab does this for its own maps; every effect above would be looked at the same way in the other games.

The behaviour is built in `games/shooters_edge/games/rtcw/client`, which is GPL-3.0-or-later. A session that
has not read that directory builds it anew from this row and the clean room's answers (`lift`).

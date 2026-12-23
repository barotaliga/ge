Status: done
Milestone: **What is only known where it is drawn is heard**: a drawn effect (a brick that lands, a body on fire, a thing that flies) tells the playback a sound once, or a hum for as long as it is told of again, each hum with its own identity and loudness; an entity's loop follows a loudness that changes while it plays
Exit: it lives in `games/shooters_edge/client` with its test and lab; the games already in use it or name why not; Return to Castle Wolfenstein's module keeps only its numbers and names (its own move is row M77fl)
Labs: a headless test that a hum begins, follows its loudness and ends; the sound labs

**Why (2026-12-22).** Every game's debris, casings and fires can then be heard. The loop player reads a loop's loudness only as it begins, so a fire that grows or a stream swept past the listener stays as loud as it started: that part helps every game at once.

**What is in (2026-12-23).** Built from this row alone; `games/shooters_edge/rtcw/` was not read.

- `client/drawn_sounds.hpp`: the box a drawing tells (`drawn_sounds().once(...)`, `.hum(...)`) and
  the playback empties each frame. A hum is told again every frame it is drawn, under a number of its
  own (`hum_id(kind, which)`), with its place and loudness; untold for a tenth of a second, it fades.
  Hums have four voices of their own, so they never take one from a game's own sounds; with more
  than four, the loudest are heard.
- `Channels::level` (`engine/audio/channels.hpp`): a sounding slot's loudness set while it plays. The
  entities' loops call it every frame.
- Test `tests/shooters_edge_drawn_sounds_test.cpp`; lab `se-drawn-sounds` (a jet swept past, bodies
  on fire, a loop turned up and down).

**Nothing turns itself on.** Both parts are off until a game asks: `DrawnSwitches` in
`client/drawn_sounds.hpp`, handed in by the game's adapter (`GameAdapter::drawn`), each switch bound
to a setting of the game's own or on for good. A game that hands in none sounds as it always did,
and the settings of one game are never registered in another.

**Who uses it.**

| Game | |
| --- | --- |
| Quake | the flamethrower's jet roars from its nearest flame and grows with it, a burning body crackles (`client/thrown_fire.cpp`). Before, only the server's whoosh was heard, one each 0.6 s; it is still there, over the steady fire. Off by default: Quake's `s_flames` |
| Quake II | nothing on. A loop whose server sends its loudness (the extended protocol) would follow it with `loops_follow`; the game may take it up with a setting of its own |
| Quake III Arena | the splats of bodies and gibs go through the shared box, in place of a queue of its own. Its reader takes them with the snapshot, as before, so a recording still sounds the same (`DemoState::takes_drawn_once`) |
| Quake's spent cases | keep their route (`FxFrame::sounds`): they are told and heard in one call, with the case's own pitch, and nothing is gained by moving them |
| Return to Castle Wolfenstein | its spirits, burning bodies and pieces hum through the box, its effects' one-shots go through it, and its loops follow their loudness (row M77fl); both on for good, as the original has them |

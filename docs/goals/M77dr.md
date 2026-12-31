Status: done
Milestone: **Rounds that meet players where the shooter saw them, for every classic game**: the places every body had over the last half second, and a sweep against them, in the shooter genre, so Quake, QuakeWorld, Quake II and Quake III Arena servers offer lag compensation too
Exit: a keeper of past places and a sweep over them in `genres/shooter`, over the world's trace the game hands in; each classic game's server has it as one setting, off by default (Return to Castle Wolfenstein's match moves onto it in M77eu)
Labs: `antilag-q1`, `antilag-q2`, `antilag-q3`: hits at 0, 100 and 200 ms with it off and on

What it does, in plain words. Each frame the server keeps where every body stands, with its box, for
half a second. A shot names the moment its shooter saw; a moment between two frames is as far between
their places. The shot is swept with everyone else put back to then. Whoever it meets is hit only
when a line from the gun to where they are now is clear too, so nobody is hit behind the wall they
have since reached; otherwise the shot is swept again with everyone where they are. A body that
teleports, dies or comes back loses its past.

**Where it is.** `genres/shooter/antilag.hpp`: the history (`antilag_record`, `antilag_clear`), a
place at a moment (`antilag_place`; `antilag_past` for a moment a command names), everyone moved and
put back (`antilag_rewind`, `antilag_restore`) and the whole shot with the second sweep
(`antilag_shot`). Quake's and Quake II's servers had a rewind already (M18x) and use it now;
`sv_antilag_cover` (off there, as before) adds the clear line. Quake III Arena's is new:
`games/shooters_edge/games/q3/server/q3_antilag.hpp`, `sv_antilag` 0 by default, with cover on. A game's
part is its bodies by slot (`count`, `meets`, `at`, `put`), the moment, and its own trace.

**What the labs found.** Quake II's server kept a frame's time under a number one below the one on
the wire, so its rewind stopped a frame short (100 ms: 1 shot in 7 hit at 100 ms) and its pings read
100 ms low. Both are right now.

| Ping | Quake off / on | Quake II off / on | Quake III Arena off / on |
| --- | --- | --- | --- |
| 0 ms | 100% / 100% | 31% / 100% | 69% / 100% |
| 100 ms | 20% / 100% | 15% / 100% | 11% / 100% |
| 200 ms | 6% / 100% | 15% / 100% | 5% / 100% |

The shares of shots that hit a player who strafes, aimed at where the shooter's screen shows him. A
server that runs in steps (Quake II's 10 a second, Quake III Arena's 20) misses with it off even
with no lag at all.

**Beside the engine's.** `engine/net/replicate.hpp` rewinds its own replicated rows: there a moment
is a tick of the snapshot ring and a place is a row of quantized fields. The two share the idea and
no record, so neither calls the other.

Status: done
Milestone: **The standalone bots join Return to Castle Wolfenstein's servers**: its module in `bot/` (`docs/sebot.md` § A game's module), so `sebot connect --game=rtcw` seats bots in a match as real clients, as it does for the three older games
Exit: `sebot connect <host:port> --game=rtcw` joins our match server and the original's, picks a side and a class, and plays a match with its objectives; a lab runs it over the simulated network
Labs: `sebot-rtcw-versus`

**Belongs to the standalone bots' work (M100, the Game Engine project), not to the game's port.** It
was the last part of M77k, moved here on 2026-12-25 so that M77k and M77 close on what is theirs.

**Done.** `bot/rtcw/` (its own GPL-3.0-or-later `LICENSE.md`) and `shooters_edge_rtcw_netclient`.
What the bots do on each kind of map is in `docs/sebot.md` § A game's module. Held by
`tests/rtcw_sebot_test.cpp` on our server; four of them joined the original's dedicated server on
mp_castle, took sides and classes and in five minutes blew the West Gate, the Hallway Gate and the
coffin. Six minutes a map in the `sebot-rtcw-versus` lab, four standalone Allies against four of the
game's own Axis bots:

| Map | Score, ours : the game's | Charges armed | What happened |
| --- | --- | --- | --- |
| castle | 33 : 87 | 4 | the West Gate and the Hallway Gate blown |
| village | 28 : 30 | 1 | the crypt blown open, the gold stolen, the courtyard taken twice |
| destruction | 72 : 68 | - | the control points change hands |
| sub | 0 : 1 | 8 | two rounds won: the Filtration Door, the Storage Door and the submarine blown |
| depot | 24 : 21 | - | the East Gate blown, the forward area taken twice |
| beach | 10 : 27 | 4 | both ways through the sea wall blown |
| assault | -2 : 20 | - | the Allies hold it, with more deaths than kills |
| base | 0 : 2 | 0 | nothing blown then: see below |

**base, after the shared brain's fixes** (the pool's ladders that begin in mid water, a door narrower
than the grid, steps given up on forgiven when no way is left). Six minutes each, the same lab, the
narrow doors off and on:

| Match | Score, ours : the game's | Charges armed | Blown |
| --- | --- | --- | --- |
| seed 1, off | -3 : 0 | 0 | nothing |
| seed 1, on | 19 : 3 | 1 | the South Radar |
| seed 2, off | 5 : 12 | 0 | nothing |
| seed 2, on | 15 : 0 | 3 | the North Radar, the South Radar |

**Left, in the brain every game's bots share (GPL-2.0-or-later).** On beach those with nothing to blow
up walk against the sea wall till it is down: a way through a standing wall is planned like any
other.

Found on the way: a player shot down at a mounted gun by two blows in one frame kept the gun's mark
into the next life and could not walk (`rtcw_match_to_limbo`, `tests/rtcw_match_mounted_test.cpp`).

**What there was to build on.** The game's network client on the kit joins both programs' servers by
the original's own protocol (`games/rtcw/net/`, held by the `se-rtcw-interop` lab). The game's own match
bots (`games/rtcw/server/rtcw_match_bots*`, M77cd, M77fv) know the classes, the objectives and all eight
maps, seated on the server; they stay in its module, as Quake III Arena's do. What `bot/` lacked: the
`SquadGame` row, a client library with no window (`shooters_edge_rtcw_netclient`, as M100b0 made for
the others) and the mirror that fills a bot's world from what its client was sent.

**Licence.** The game's module is GPL-3.0-or-later and `bot/` is GPL-2.0-or-later: a module for this
game in `bot/` needs a `LICENSE.md` of its own at the higher tier (`docs/shooters-edge.md` §
Licensing), and a `sebot` built with it goes out as GPL-3.0-or-later.

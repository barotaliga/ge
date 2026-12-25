Status: open
Milestone: **The standalone bots join Return to Castle Wolfenstein's servers**: its module in `bot/` (`docs/sebot.md` § A game's module), so `sebot connect --game=rtcw` seats bots in a match as real clients, as it does for the three older games
Exit: `sebot connect <host:port> --game=rtcw` joins our match server and the original's, picks a side and a class, and plays a match with its objectives; a lab runs it over the simulated network
Labs: a `sebot-rtcw-versus` beside `sebot-q3-versus` (planned)

**Belongs to the standalone bots' work (M100, the Game Engine project), not to the game's port.** It
was the last part of M77k, moved here on 2026-12-25 so that M77k and M77 close on what is theirs.

**What is there to build on.** The game's network client on the kit joins both programs' servers by
the original's own protocol (`rtcw/net/`, held by the `se-rtcw-interop` lab). The game's own match
bots (`rtcw/server/rtcw_match_bots*`, M77cd, M77fv) know the classes, the objectives and all eight
maps, seated on the server; they stay in its module, as Quake III Arena's do. What `bot/` lacks: the
`SquadGame` row, a client library with no window (`shooters_edge_rtcw_netclient`, as M100b0 made for
the others) and the mirror that fills a bot's world from what its client was sent.

**Licence.** The game's module is GPL-3.0-or-later and `bot/` is GPL-2.0-or-later: a module for this
game in `bot/` needs a `LICENSE.md` of its own at the higher tier (`docs/shooters-edge.md` §
Licensing), and a `sebot` built with it goes out as GPL-3.0-or-later.

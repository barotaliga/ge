Status: done
Milestone: **Signs over players' heads in every multiplayer game**: a small picture turned to the eye over a player who calls something out, types, was not heard from for a second, cannot be hurt yet or waits for help; who may see each (all, or his side) is a table the game fills; a game that never had them keeps them off until asked
Exit: it lives in `genres/shooter` for the rules, `games/shooters_edge/client` for the picture with its test and lab; the games already in use it or name why not; Return to Castle Wolfenstein's module keeps only its numbers and names
Labs: a picture lab of a match with each sign; a test of who sees which

**Why (2026-12-22).** A player's machine that went quiet and a teammate who types are worth seeing in the older team games too.

The behaviour is built in `games/shooters_edge/games/rtcw/client`, which is GPL-3.0-or-later. A session that
has not read that directory builds it anew from this row and the clean room's answers (`lift`).

**Done (2026-12-23), in our own design from this row.** The rules are `genres/shooter/signs.hpp`: what a
player is up to (`SignFacts`), the marks that gives him, and a table of rows, the first that holds
winning (`kSigns`: not heard from, waits for help to his own side only, calls out, types, cannot be
hurt yet). The pictures and their places are `games/shooters_edge/client/hud/signs*.cpp`. The setting is
`r_player_signs`, off by default and held off in classic mode; Quake and Quake II offer it in
their own layers (`classic/sign_switches.hpp`), and a game that does not has no such setting. The lab is `se-signs`; who sees which
is `tests/shooter_signs_test.cpp` and `tests/shooters_edge_signs_test.cpp`.

What each game tells, and so which signs it can show:

| Game | Calls out | Types | Not heard from | Why not |
| --- | --- | --- | --- | --- |
| QuakeWorld (joined, watched, recorded) | his chat line | `chat` in his user info, which our client now sends while its console or chat line is open | the age of his last command, sent with every player | a multiview recording keeps no such age |
| Quake (the window's own server) | his chat line | `chat` in his user info | no | its bots never go quiet |
| Quake II | his chat line | no | no | its protocol carries neither |
| Quake III Arena | the typing balloon covers it | its own balloon, always on as the game has it | its own, always on | its table is the shared one with its own pictures |

"Cannot be hurt yet" and "waits for help" have their rows and pictures; no older game has such a
state. The Return to Castle Wolfenstein module moved onto the shared table in row M77fg.

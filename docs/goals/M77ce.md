Status: in progress
Milestone: **The multiplayer match's rules are whole**: what players say and type, what an operator types and sets, and what a map may ask for, all as in the original game
Exit: every row of the multiplayer rules' ledger is built and held by a test, or not taken with its reason; the same for the match's rows of the server's ledger; two people on one server chat, call voice lines, follow, vote and are refused, banned or told as they would be in the original
Labs: `se-rtcw-match`

**What players say and type (2026-12-22).** `rtcw/server/rtcw_match_talk.hpp`: chat to everyone, to
the side, to one player and from limbo, canned orders and voice lines, with the original's limit on
how often one calls out; watchers are heard by watchers alone. `rtcw/server/rtcw_match_where.hpp`: the
map's named places, told with a side's chat and in the team list each player is sent every second.
A watcher follows by name, number, and the next or the one before. The cheats
(`rtcw/server/rtcw_game_cheats.hpp`) work in a match with its own guns and items. Names are made
seemly as the original does, a new one is told to all, and a word nobody knows is answered.
Tests: `tests/rtcw_match_talk_test.cpp`, `tests/rtcw_match_where_test.cpp`.

Next: the server's gate and console (bans, passwords, lives across a reconnect, moving a player
to a side, inactivity), then what a map or an operator may change of the world (speed, gravity,
knockback, lag compensation, items that come back).

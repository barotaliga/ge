Status: done
Milestone: **The multiplayer match's rules are whole**: what players say and type, what an operator types and sets, and what a map may ask for, all as in the original game
Exit: every row of rank 1 and 2 of the multiplayer rules' ledger is built and held by a test, not taken with its reason, or another open row's; the same for the match's rows of the server's ledger; two people on one server chat, call voice lines, follow, vote and are refused, banned or told as they would be in the original
Labs: `se-rtcw-match`

**What players say and type (2026-12-22).** `rtcw/server/rtcw_match_talk.hpp`: chat to everyone, to
the side, to one player and from limbo, canned orders and voice lines, with the original's limit on
how often one calls out; watchers are heard by watchers alone. `rtcw/server/rtcw_match_where.hpp`: the
map's named places, told with a side's chat and in the team list each player is sent every second.
A watcher follows by name, number, and the next or the one before. The cheats
(`rtcw/server/rtcw_game_cheats.hpp`) work in a match with its own guns and items. Names are made
seemly as the original does, a new one is told to all, and a word nobody knows is answered.
Tests: `tests/rtcw_match_talk_test.cpp`, `tests/rtcw_match_where_test.cpp`.

**Who is let in and who is removed (2026-12-22).** `rtcw/server/rtcw_match_gate.hpp`: the
operator's list of addresses, the password, one set of lives a round for each player, the idle warned and
removed, `forceteam` and `entitylist`. With it each side's own lives, a cap on how many fight, the
fallen made to join the wave after a time, a line for joining players, each side's score told to
whoever shows it, the scores shown to the fallen, and watchers at the map's own view with bare hands.
Test: `tests/rtcw_match_gate_test.cpp`.

**What an operator and a map may change (2026-12-22).** `g_speed`, `g_gravity`, `g_knockback`,
`dmflags`, `g_fastres`, `g_altStopwatchMode`, `pmove_fixed` and `pmove_msec`; lag compensation
(`g_antilag`, `rtcw/server/rtcw_match_past.hpp`: bodies put back to where the shooter saw them, nobody
hit behind a wall); the dead look toward the nearest medic; flags held with the use key; a map's
`target_script_trigger` and `target_score`, and its script told that a thing was used. A blast takes
all its harm from walls and things (the campaign's easing by skill reached them before).
Tests: `tests/rtcw_match_ways_test.cpp`, `tests/rtcw_match_flags_test.cpp`,
`tests/rtcw_match_script_test.cpp`.

**What is written down (2026-12-22).** `g_log` and `g_logSync` keep the match's log, a line for each
thing that happens (`rtcw/server/rtcw_match_log.hpp`); `g_scriptDebug` prints each step of a map's
script; `g_smoothClients` sends the others with their speed and a client glides them between frames.
Tests: `tests/rtcw_match_log_test.cpp`, `tests/rtcw_match_dedicated_test.cpp`.

What is left in the ledgers: the rows of rank 3; the map's kinds of match (M77cj); the flamethrower
(M77ck); the words of the network's ends and the bots' setting, which are the kit's. What other games
could use of this: M77dr, M77ds and M77dt.

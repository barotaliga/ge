Status: done
Milestone: **The older games' weapons in Return to Castle Wolfenstein's rules**: `sv_wear q1`, `q2` or `q3` makes the players' weapons fire as that game's do, in the campaign and in a match
Exit: a match and a campaign level played with Quake's, Quake II's and Quake III Arena's weapons; everything as before with the setting empty
Labs: `se-rtcw-match --wear=q1`, `rtcw-play --wear=q1`, `se-rtcw-level --wear=q1`

Done 2026-12-23. What is held keeps its name, its model and its ammunition; the shot, the clock, the rounds a
shot takes and the numbers are the other game's. Which weapon stands for which, by the part it plays, is the
table at the head of `games/rtcw/defs/rtcw_worn_arms.hpp`; the numbers are read from `games/q1/defs`, `games/q2/defs` and `games/q3/defs`
(Quake's pace is held to `profiles/arsenal.hpp` by a test), a match's or single player's where a game has both. The trigger is
`games/rtcw/defs/rtcw_worn_hands.hpp`, run by the server and by a player's own prediction, and the shots
`games/rtcw/server/rtcw_worn_shots.hpp`. A server tells `sv_wear` only when something is worn, so the wire is
unchanged without it. The campaign's characters keep their own weapons.

Checked on the real packs: the tester plays escape1 to its exit with each of the three (and as recorded with
none), and bots fight mp_beach with each. `tests/rtcw_worn_arms_test.cpp`, `rtcw_worn_shots_test.cpp` and
`rtcw_remote_test.cpp` hold the numbers, the shots and the prediction.

The rest of the older games' parts here is M77gl (the window), M77gm (items and bots), M77gn (figures, maps and
sounds) and M77go (movement).

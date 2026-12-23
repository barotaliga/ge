Status: done
Milestone: **Bots play every multiplayer map to its end**: Return to Castle Wolfenstein's own match bots know what each of the eight maps is fought over in every kind of match it has a script for, checkpoints included, and use the airstrike, grenades, lifts and mounted guns
Exit: `se-rtcw-match` plays every map and kind to its end with its objectives fought over (`--content`), and its own ground holds a digest for what each new skill does
Labs: `se-rtcw-match`

Under M77i (the match and its rules), over `kits/gen3`'s bot library and bot map builder.

**Built (2026-12-22).** `server/rtcw_bot_map.hpp` makes the bot map of a match from its map and its
script: walls that may go (blown up, slid or lifted away) are built as ground that opens and shuts
with them during the match, so there is a way through a wall from the moment it falls.
`server/rtcw_match_bot_arms.hpp` holds the grenades, the lieutenant's smoke and artillery and the
mounted guns. When there is no way to what is worth most, bots clear a wall with grenades or pull a
lever. They leave ground that is about to blow, find the gap beside a gate that stands half open,
and go round a place where they were held up twice.
`tests/rtcw_bot_map_test.cpp`, `tests/rtcw_match_bots_test.cpp`.

Two things of a match's script were never told, so that objectives did not end a match and levers
opened nothing: a brush used to pieces (`rtcw_game_breaks`), a script trigger used
(`rtcw_game_switches`). And a player killed by a blast with a live grenade in hand let it fall into
the list the server was walking, which crashed it on mp_sub (`rtcw_game_missiles`).

**Every map, six a side** (`se-rtcw-match --content --bots=6`; the end, in game time):

| Map | Objective | Checkpoint |
| --- | --- | --- |
| mp_assault | Allies, 600 s (the clock) | Allies, 605 s |
| mp_base | Allies, 97 s | Allies, 86 s |
| mp_beach | Allies, 344 s | not for this map |
| mp_castle | Axis, 480 s (the clock) | not for this map |
| mp_depot | Allies, 3552 s | Allies, 912 s |
| mp_destruction | not for this map | Allies, 238 s |
| mp_sub | Axis, 720 s (the clock) | Allies, 324 s |
| mp_village | Axis, 600 s (the clock) | Axis, 302 s |

A stopwatch's round plays as the objective's does, capture and hold as the checkpoints'. mp_depot
has no winner when its 15 minutes are up, so the match plays on until somebody wins, as the
original's does. With four to eight a side its objective match took 610, 223, 3552, 2529 and
3447 s: bigger sides hold each other longer. A leap a bot falls short of twice is gone round, and a
mounted gun with no other way to it is left to stand: one bot of eight had climbed and fallen its
whole life for one there.

Next: M77do, M77dp, M77dq (what other games can use of this).

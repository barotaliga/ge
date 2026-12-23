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
(`rtcw_game_switches`).

**Every map, six a side** (`se-rtcw-match --content --bots=6`; the end, in game time):

| Map | Objective | Checkpoint |
| --- | --- | --- |
| mp_assault | Allies, 600 s (the clock) | Axis, 607 s |
| mp_base | Axis, 900 s (the clock) | Axis, 177 s |
| mp_beach | Allies, 445 s (the documents sent) | not for this map |
| mp_castle | Allies, 272 s (the obelisk away) | not for this map |
| mp_depot | Allies, 939 s (the gun blown up) | Allies, 593 s |
| mp_destruction | not for this map | Axis, 549 s |
| mp_sub | Allies, 282 s (the submarine blown up) | Axis, 548 s |
| mp_village | Axis, 600 s (the clock) | Axis, 600 s |

A stopwatch's round plays as the objective's does, capture and hold as the checkpoints'. mp_depot
has no clock that ends it: with five to eight a side its objective match ends in 12 to 26 minutes,
with four a side it was still going after an hour. A leap a bot falls short of twice is gone round,
and a mounted gun with no other way to it is left to stand: one bot of eight had climbed and
fallen its whole life for one there.

Next: M77do, M77dp, M77dq (what other games can use of this).

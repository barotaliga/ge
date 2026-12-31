Status: done
Milestone: **Return to Castle Wolfenstein's looping sounds carry as far as in the original**: fires, machines, moving doors, thrown rockets and held guns die out where the game has them die out
Exit: a fire, a machine and a flamethrower measured at several distances in the original and here give the same curve; no other game changes
Labs: none of its own: `rtcw_loops_heard_test` holds the measured curve, `rtcw_demo_play_test` the speakers' reach and the moving parts' middles

**Measured (2026-12-23).** Loudness by distance, each as a part of its own loudest. The original's is
read off its mixer with one loop left sounding, the listener facing it (a burning beam in `sfm`, a
tram's motor in `swf`, a flamethrower's jet set down in `sfm`): all three have one curve. Ours is the
root mean square of the playback's output for the game's own three recordings, alike to two digits.

| Units away | 59 | 150 | 300 | 400 | 500 | 700 | 900 | 1100 | 1300 | 1400 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| The original | 1 | 0.93 | 0.82 | 0.73 | 0.64 | 0.48 | 0.32 | 0.16 | 0 | 0 |
| Ours before | 0.82 | 0.55 | 0.10 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| Ours now | 1 | 0.94 | 0.82 | 0.74 | 0.66 | 0.50 | 0.34 | 0.18 | 0.02 | 0 |

The original counts in whole steps of 1 in 45 and rounds down, which is the 0.02 between them.

**What changed**, all in `games/shooters_edge/games/rtcw/client`:

- `rtcw_loops_heard.hpp` works out how loud each loop is at the eye and hands the playback that
  loudness with no fall-off of its own.
- Loops of one recording are one voice, as loud as they are together and from the side they are heard
  on. Up to 69 speakers stand within reach of one another in a level (`dig`), and the playback has
  ten loop voices; of different recordings there are at most ten in reach, but for a few places in
  `escape1`, `mp_assault`, `mp_sub` and `mp_depot` (18 at most, walls not counted). There the
  quietest are left out.
- A loop stands under a sound that is over at once, 90 to 127, as in the original. They were alike.
- 27 speakers in the levels name a reach of their own, from 256 to 2000 units. It is followed.
- A moving part of the map (a door, a tram) sounds from its middle. It sounded from its origin, which
  for most is the map's.
- A loop told by a named sound plays that name's first recording. It was silent.
- The hums of drawn effects (a burning body, a spirit) reach as far.

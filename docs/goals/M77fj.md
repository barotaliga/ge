Status: done
Milestone: **Return to Castle Wolfenstein's campaign bot finds its ways by the shared search**: the module's own finder goes, and what it knows of its game is handed in
Exit: `games/shooters_edge/games/rtcw/` holds no way search of its own (`rtcw_tester_way.*` and what follows its ways by keys are gone or are only the game's zones, carries and things handed to `kits/shooterbots/way.hpp`); the tests of its two test levels hold; all 88 recorded runs reach their exits and are recorded anew
Labs: `rtcw-play`, before and after: runs that end, the time of each, deaths; `se-way`

For a session on the GPL-3.0-or-later side. The search was built in M77df and M77dl from questions
and answers (`docs/clean-room/shooterbots-way-finding/`): answer 28 lists what the tests of the
module's own finder hold it to, answer 27 the numbers of its body.

**How.**

- The body is a `WayWalker`: half width 18, 24 below the origin, 48 above standing and 24 stooped,
  eyes 40, afloat from water 8 over the origin (`waist`), step 18, jump 270 onto 56, 256 a second
  (352 at a sprint) and 80 stooped, floats 14 deep,
  a floor steeper than 0.8 only for want of better (`sure_floor`), 12 s of air, and what a fall does
  (242 units 10, 300 15, 362 25, 419 50, 481 all of it) as `fall_harm`.
- The level is a `WayLevel`: one sweep over what the campaign's server holds solid, without bodies,
  opening doors and boards a shot breaks. Those are `WayZone`s of the kind `open`, a trap or a flame
  is a `risk`, a locked door a `bar`; a lift is a `WayCarry`; whatever moves is a `WayThing`.
- `WayFeet` gives the keys for the leg he is on, `WaySearch::find` with `WayAim::hidden` and `sight`
  the places to hide and to shoot from, `way_barred` what stands in the way.

**What was built.**

- `rtcw_tester_way.*` holds no search: it hands the kit his body (`rtcw_way_body`), the level as one
  sweep, and the doors, traps, blades, lifts and ladders as zones and carries. `rtcw_tester_feet.*`
  turns `WayKeys` into this game's keys: it waits out the 850 ms between two jumps, faces a ladder
  before he takes hold, comes to a leap no faster than he can stop, and brakes where his own pace
  would carry him over an edge or past the ledge he means to land on.
- His search lives behind nobody's setting: only the tester and its lab call it, and no player ever
  meets him.

**What the levels showed.** Each fault was found by staging its place alone, from many starts:

| Where | Fault | Mended by |
| --- | --- | --- |
| boss2, sfm, xlabs | armour and first aid two units beyond the reach he was given, so given up | the reach read from the rule that hands things out |
| tram | off a roof at a run, past the ledge under it | slows until what he falls onto is under him |
| crypt2 | a swinging blade waited for in its path; fire round a treasure he had just taken | waits further off; a step of the plan leads him away |
| dig | off a narrow board over a pit as he turned onto it | brakes |
| church, dig | shot in a hiding place with a shoulder out | 20 units to spare on each side |
| any | a save kept in the middle of a fall | none is kept while he falls |
| swf | a minute of looking through the lake for a pickup out of reach | no way longer than he would go is looked for, and an errand ends with its step |
| swf, dam, norway | a flooded opening, a leaning ladder, a notch with steep sides never entered | the kit's search (M77gd) |
| castle | shot in the doorway of a double door by riflemen at the corridor's far end, 600 times | the plan has him open it, step out of their line and wait |
| any | hung on rungs that are not on his way | he counts as standing there and asks for a new way |

**Before and after.** `rtcw-play` over all 88 runs (22 levels, four skills), both bots under the same
rules (M77ck's):

| Level | deaths before | after | seconds played before | after |
| --- | --- | --- | --- | --- |
| boss1 | 3 | 5 | 566 | 531 |
| boss2 | 587 | 526 | 767 | 731 |
| castle | 261 | 107 | 1715 | 1550 |
| chateau | 75 | 23 | 1287 | 1081 |
| church | 14 | 17 | 899 | 980 |
| crypt1 | 14 | 27 | 1848 | 1713 |
| crypt2 | 17 | 53 | 1535 | 1453 |
| dam | 52 | 0 | 1251 | 1023 |
| dark | 34 | 84 | 1343 | 1298 |
| dig | 289 | 121 | 1131 | 826 |
| end | 143 | 85 | 1391 | 1941 |
| escape1 | 0 | 0 | 728 | 573 |
| escape2 | 0 | 0 | 1227 | 1110 |
| factory | 9 | 3 | 1147 | 971 |
| norway | 202 | 161 | 1746 | 1367 |
| sfm | 56 | 38 | 1142 | 1078 |
| swf | 48 | 2 | 1660 | 1694 |
| trainyard | 21 | 17 | 952 | 1059 |
| tram | 39 | 1 | 1150 | 1135 |
| village1 | 7 | 3 | 1057 | 1242 |
| village2 | 95 | 85 | 1404 | 1146 |
| xlabs | 351 | 289 | 2001 | 1576 |
| **all** | **2317** | **1647** | **27947** | **26078** |

All 88 runs reach their exits, before and after. How often he dies in one level is luck as much as
skill (the smallest change moves every fight), so only the sum says much. What remains hard is the
fighting, not the way: boss2, xlabs, norway's yard and castle's double doors.

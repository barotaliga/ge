Status: in progress
Milestone: **Return to Castle Wolfenstein's campaign bot finds its ways by the shared search**: the module's own finder goes, and what it knows of its game is handed in
Exit: `games/shooters_edge/rtcw/` holds no way search of its own (`rtcw_tester_way.*` and what follows its ways by keys are gone or are only the game's zones, carries and things handed to `kits/shooterbots/way.hpp`); the tests of its two test levels hold; all 88 recorded runs reach their exits and are recorded anew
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

**What to look at first.** In single player 850 ms must pass between two jumps (500 in
multiplayer), and the feet know no such rest: a leap asked for too soon walks him off the edge, so a
leg that jumps waits for it before the run-up. The feet were held to Quake's and Quake II's moves;
this game's sprint, its stamina and its slow stooped step are not tried. A search asked in the middle of a fight should
use `begin` and `work`, a few hundred places a frame.

The kit's search is off in every game (M77df): this row turns it on for this game's bot only, behind
this game's own setting.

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
| any | hung on rungs that are not on his way | he counts as standing there and asks for a new way |

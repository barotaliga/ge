Status: open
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

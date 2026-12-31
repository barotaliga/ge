Status: done
Milestone: **An engineer bot whose dynamite counts**, in Return to Castle Wolfenstein's match
Exit: `se-rtcw-match --maps=mp_beach --wear=q2 --physics=q2 --body=q2 --seconds=300` breaches the Sea Wall, and a test where dynamite from the first place would fall outside the ground sees it laid from another
Labs: `se-rtcw-match`

The Allies' engineer on mp_beach laid dynamite at the Sea Wall door again and again from one spot and never
blew it.

**The cause (2026-12-24)** was not the one guessed when the row was written: the dynamite lay in the ground
and was never armed. It lay further below his eyes than the pliers reach, so he stooped; stooped, his eyes
were near enough to work from a stand, so he stood up again, and so on each frame until it went out. A tall
player on flat ground meets the same as soon as it lies 33 units off. Two more faults did lay it outside:
he let go of it while still turning, and at a place right above or below the goal, a floor away (mp_castle).

**Built** in `games/rtcw/server/rtcw_match_bots.cpp`:
- `ply`: whether he stoops is judged by where his eyes would be standing and stooped, never by where they
  are. Defusing goes the same way.
- `lays_well`: the throw is foreseen by the rules' own flight, and dynamite is laid only where it comes to
  lie in the goal's ground, in reach of the pliers. From too far off he goes nearer; at a place where it
  can't, the place is dropped for another (`unlearn`), or the goal left for a while when there is no other.
- A place a floor away is not reached, and dynamite outside the ground is not armed.

**Measured** over 65 matches before and after: the 13 pairs of map and kind of match, with four and seven a
side and with four in Quake's, Quake II's and Quake III Arena's weapons, movement and box.

| | Laid | Armed | Of those, outside every ground |
| --- | --- | --- | --- |
| Before | 174 | 82 | 6 |
| After | 96 | 72 | 0 |

Fewer are laid because each counts. What is not armed now is an engineer shot over it. mp_castle's West Gate
falls at 54 s (was 219 s), and the match of the row's exit has the Sea Wall down at 55 s (was never).

`se-rtcw-match` now tells where each dynamite was armed and in which ground, and counts `laid`, `armed` and
`astray`. Held by `tests/rtcw_match_bots_test.cpp`: `rtcw_match_bots_stoop_to_dynamite` and
`rtcw_match_bots_lay_where_it_counts`.

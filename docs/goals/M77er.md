Status: done
Milestone: **Quake II's bullets fly along a whole degree**: the game turns an aim into angles in whole degrees before it spreads a bullet, a pellet or a thrown grenade, so a shot lands up to a degree right of and above the crosshair
Exit: with `aimfix 0` Quake II's bullets, pellets and launched grenades leave along the aim cut to whole degrees as the original's do, and with `aimfix 1` along the aim itself; `gun-range-q2` aimed at (2.6, 134.7) agrees with the original for both; the bots' runs on Quake II re-read
Labs: `gun-range-q2`

**Why.** The original, aimed at pitch 2.6 yaw 134.7, put the middle of every bullet gun's pattern 90 to
100 units right and 73 to 92 up at 8192 units (M77ek), about 0.65 degrees. Ours is centred on the aim.
At 500 units that is 6 units: a player never sees why, but it is how the game shoots. The rail, the
bolts and the rockets go straight.

**Why a row.** It moves every hitscan shot in the game, so the bots' aim and their recorded runs move with
it, and a server owner may want the honest aim: `aimfix` already means that for the muzzle's offset.

**Built (2026-12-26).** The cut stands in the shared shots (`games/shooters_edge/q2/defs/q2_shots.hpp`:
a round's spread and a grenade's throw go about `turned` of the aim) with the angles in
`q2_whole_aim.hpp`, so Quake II's guns shoot so at home and lent to Quake and Quake III Arena; the hand
grenade and The Reckoning's trap leave the same way. `aimfix 1` keeps the fractions, and so does a shot
the aim help bent onto a player. A shot into water spreads again about a whole degree too. The blow still
pushes along the true aim.

`gun-range-q2 --aim=2.6,4.7` (and `--aimfix=1`) hold it: no fault at (0, 0), (2.6, 4.7) or with `aimfix 1`.
The original, fired level and at (2.6, 134.7) with its own shots logged, agrees, and showed one thing more:
the machinegun's shake of 0.7 degrees goes with the cut, so held at a whole degree its bullets lie 37 to
38 thousandths off at most, not 49.

**Left.** Return to Castle Wolfenstein's rules firing Quake II's guns hand out the uncut aim
(`rtcw/server/rtcw_worn_q2_shots.cpp`, `turned`: one line, that module's own licence). Quake II's monsters
aim their bullets, pellets and grenades true, where the original cuts theirs as well.

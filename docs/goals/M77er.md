Status: open
Milestone: **Quake II's bullets fly along a whole degree**: the game turns an aim into angles in whole degrees before it spreads a bullet, a pellet or a thrown grenade, so a shot lands up to a degree right of and above the crosshair
Exit: with `aimfix 0` Quake II's bullets, pellets and launched grenades leave along the aim cut to whole degrees as the original's do, and with `aimfix 1` along the aim itself; `gun-range-q2` aimed at (2.6, 134.7) agrees with the original for both; the bots' runs on Quake II re-read
Labs: `gun-range-q2`

**Why.** The original, aimed at pitch 2.6 yaw 134.7, put the middle of every bullet gun's pattern 90 to
100 units right and 73 to 92 up at 8192 units (M77ek), about 0.65 degrees. Ours is centred on the aim.
At 500 units that is 6 units: a player never sees why, but it is how the game shoots. The rail, the
bolts and the rockets go straight.

**Why a row.** It moves every hitscan shot in the game, so the bots' aim and their recorded runs move with
it, and a server owner may want the honest aim: `aimfix` already means that for the muzzle's offset.

Status: open
Milestone: **The live map shows the players of the third generation's games**: a match of Quake III Arena or Return to Castle Wolfenstein watched from above draws every player, not the map alone
Exit: on the live map of a recording of either game every living player stands where the match has him, in his side's colour, named and turned his way, the followed one glowing though his own recording does not list him; `se-live-map` counts them; the two older games' pictures are unchanged
Labs: `se-live-map`

Found on 2026-12-25 closing M77k: `labs se-live-map --game=<paks>/rtcw/main --demo=<match>.dm_60` draws
`mp_beach` whole, water and all, and no player (`figures-drawn` 0). `livemap/live_map.cpp` (`playing`)
takes a player for present when his entry names a model of the listed kind. The games on the kit draw
their players themselves and name none, so nobody is placed, not even as the dot the map falls back
to. What it needs, in the live map and not in either game:

- a player is on the map when he is present, whether or not he names a listed model;
- the player whose recording it is stands where his eye is, since the snapshots leave him out;
- his side's colour comes from the state's team where the game has no palette of its own;
- a small figure off the game's own skeletal or three-part model in place of the dot, if it is cheap.

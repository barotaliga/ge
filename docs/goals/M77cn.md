Status: done
Milestone: **A player's own moves felt at once, for every game on the third generation's kit**: the shots, steps, landings and pickups of a player run ahead of the server heard and seen when made
Exit: `kits/gen3` remembers what the run ahead raised and hands each thing out once, a different answer from the server being news; things walked over are taken in the guess by a rule the game hands in; both games' own copies are gone (Quake III Arena's `q3_hear_ahead` and `touch_items`, Return to Castle Wolfenstein's `hear_own_ahead` and `take_items`)
Labs: none (`tests/gen3_run_ahead_test.cpp`)

`kits/gen3/own_events.hpp` remembers the player's own events of the moves run ahead and tells each once
(`own_events_ahead`), a different answer from the server told as news (`own_events_answered`);
`run_ahead_take` in `kits/gen3/run_ahead.hpp` walks the things a move touched and takes them by the game's
own rule. Quake III Arena plays on both, its `q3_hear_ahead` and `touch_items` gone. Moving Return to Castle Wolfenstein onto it is M77fz.

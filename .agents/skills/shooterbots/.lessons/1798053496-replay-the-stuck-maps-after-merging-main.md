---
title: Replay the co-op maps after merging main, not only the tests; a count that halves names the merge
date: 2026-12-23
scope: bot/brain/mover_dodge.cpp, bot/brain/party.cpp, bot/brain/pilot_movers.cpp
concepts: [co-op, regression, bisect, frames, keys_by, moverdodge, party_stay, let_out]
---

Every suite and digest passed after a merge with main while e3m7 fell from 36 kills to 10 and e4m6
from 43 to 3: no smoke lab plays ten minutes of either. Keep the lab binary of each step
(`bin/labs-<letters>`) and replay the map that fell on the last few: two runs of a minute named the
merge. Then `--frames=<file>`: `by trap` against the pilot's own `walking the route` named the rule
that took the keys (a wall at 100 units/s dodged two seconds ahead, now only one at half his run or
more), and the helpers' lines under the leader's named who held the lift (one waiting on its top,
one under a hollow one with the leader in his way). Judge on three seeds: one seed swings by ten
kills on its own.

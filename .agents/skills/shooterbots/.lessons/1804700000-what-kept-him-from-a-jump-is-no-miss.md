---
title: A jump something kept him from is not a jump he missed
date: 2026-12-26
scope: bot/brain/pilot_jump.cpp, bot/brain/pilot.cpp, bot/brain/pilot_movers.cpp
concepts: [quake, campaign, jump, missed-jump, cut, no-route, thwarted, landing-held, gate, e4m2, e4m8]
---

"no route" at a place whose only way on is a jump: look for `missed_jump` before anything else. Two
misses cut the jump until his next goal, and lining up again some times over counts as two at once.
A gate that slams or a monster on the landing breaks the run-up off each time, so he gave up a jump
he had never tried. Whatever holds a jump back sets `thwarted_s`, and a miss soon after is none.
To find it: print the clock, the two nodes and the size of `cut` in `missed_jump` and where a plan
comes back empty; one run with that shows what a hundred frames do not.

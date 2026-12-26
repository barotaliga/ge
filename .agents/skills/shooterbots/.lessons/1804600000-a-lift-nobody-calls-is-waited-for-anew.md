---
title: A lift that never comes is waited for again at every turn of the route
date: 2026-12-26
scope: bot/brain/pilot_movers.cpp, bot/brain/pilot_plan.cpp, kits/shooterbots/nav.cpp
concepts: [quake, campaign, lift, top-called, wait, barred, pit, still-waits, e3m2]
---

The pilot bars a mover after it has waited for it some times over. Two things reset that count: a new
goal clears what is barred, and a route that turns from node to node starts the wait again. In a pit
under a lift that only its top calls, both happen every few seconds, so he stood there to the end.
`still_waits` says how many waits a mover is worth: none for such a lift in a campaign, where nobody
is up there to call it. Barring it must leave the floor under it open (`nav_under_raised`), or the
way out of the pit is shut with it.

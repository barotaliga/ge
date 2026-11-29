---
title: A Quake plat stays raised while a bot stands in its shaft
date: 2026-11-29
scope: plugins/shooterbots/pilot.cpp, plugins/shooterbots/pilot_movers.cpp, games/shooters_edge/bots/coop_episode.cpp
concepts: [under-plat, ride-out-from-under, raised-plat, named-plat, plat-field]
---

**Context:** Quake co-op sweep, mortal, beside a stand-in. e1m3's stand-in stood at the foot of
named plat *38 (t82) from 312 s to the end; e1m5's bots under *2 (t2). Quake II's bots had
`under_plat`; Quake's never did.

**Lesson:** Turning all of `under_plat` on for Quake cost e1m1 alone and e1m8 beside their
finishes (its "any raised mover's box closes the link" rule changes fights and routes far from any
plat), and so did stepping off every mover a bot waits at. What a Quake bot needs is only the
ride's part: `PilotSettings::ride_out_from_under`, a ride waited for while its plat hangs over him,
and the wait walking him off the shaft only then (`under_raised`). Two seeds of episode 1, alone
and beside: 5 finishes gained, 1 lost (a finish main does not repeat on other seeds).

**Next time:** take the narrowest piece of a Quake II pilot setting, not the setting whole, and
judge a lost finish on a second and third seed of main before believing it.

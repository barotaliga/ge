---
title: A test of a worn weapon's shot checks the path it flies by, not only the harm it does
date: 2026-12-23
scope: games/shooters_edge/rtcw/defs/rtcw_worn_arms.cpp, games/shooters_edge/rtcw/server/rtcw_worn_shots.cpp
concepts: [sv-wear, worn-arms, missile, gravity, thrown, remix]
---

`RtcwCharge::thrown` is true unless a row says otherwise, so the first worn nails and rockets were thrown
in an arc. The nail's test passed all the same: at 100 units it still met the body. A rocket at 300
missed, which is what showed it. Check the path's kind and speed as the missile leaves, and fire at two
distances.

A setting one of a game's two servers binds as a cvar and the other lists as a `GameRule` needs its help
in one place (`kRtcwWearHelp`), and is told in the system info only when set, or the wire recorded beside
the original changes.

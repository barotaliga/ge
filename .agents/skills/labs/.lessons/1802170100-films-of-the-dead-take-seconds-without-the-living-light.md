---
title: Films of falling bodies take under a minute each in the debug build with the living light off
date: 2026-12-27
scope: games/shooters_edge/games/rtcw/labs/gpu_se_rtcw_deaths_lab.cpp
concepts: [film, ragdoll, r-living, debug-build, before-after, deaths, byte-compare]
---

To show that a change of drawer moved no picture, `se-rtcw-deaths` was filmed eight ways (struck, torn
later, burst, burning, hatless, through the night scope, a match) before and after, and the frames'
checksums compared. With the living light on, one film ran past ten minutes in the debug build. With
`--cvars="r_living 0" --width=400 --height=250 --beside=0 --seconds=1.4` each takes under a minute, two at
a time, and all eight are done in three. Keep a copy of the `labs` binary from before the change, so
either side can be filmed again.

---
title: A bot that runs off an edge lands past a narrow floor; slow him by where the fall ends
date: 2026-12-23
scope: games/shooters_edge/rtcw/server/rtcw_tester_feet.cpp
concepts: [fall, brake, ledge, ladder, feet]
---

A way that falls onto a ledge says where to land, not how fast to leave. At a run he flew 60 or more
past the edge, over the ledge and down the shaft behind it: 114 deaths in eight runs of two levels,
14 once he braked whenever his own pace times the fall's time carried him past the landing
(`falls_past`). The same goes for rungs he grabs by chance beside his way: he neither falls nor
stands, so nothing in his thinking moved him. Holding on where no leg says so counts as standing.

---
title: Give a search for a pickup the longest way he would go for it, or a wide lake costs a minute
date: 2026-12-23
scope: games/shooters_edge/rtcw/server/rtcw_tester.cpp
concepts: [way-search, water, items, limit, slow-run, hang]
---

A run that seems to hang is often one search. A bot in a level with a big lake wanted a box he could
not get to, and the search looked at 440,000 places, 59 s, before it said so. He gives up any way
longer than 5 or 16 s all the same, so that limit now goes into the search (`WayGoal::most_s`) and
the answer comes at once. To find such a search: attach `gdb -p` for one backtrace, then time each
ask and print its box, the places taken up and whether a way was found.

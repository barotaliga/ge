---
title: Give a search for a pickup the longest way he would go for it, or a wide lake costs a minute
date: 2026-12-23
scope: games/shooters_edge/games/rtcw/server/rtcw_tester.cpp
concepts: [way-search, water, items, limit, slow-run, hang]
---

A run that seems to hang is often one search. In a level with a big lake the bot wanted a box he
could not get to, and the search looked at 440,000 places, 59 s, before it said so. He gives up any
way longer than 5 or 16 s all the same, so that limit goes into the search (`WayGoal::most_s`); a
search held to 16 s still looks at 100,000 places there until it leaves out those too far from the
goal to make it in time. The other half was an errand past its use: he was on his way to a place to
blow a wall down from, the step it was for ended, and he went on asking for a way back across the
lake. Drop an errand with the step it served. To find such a search: attach `gdb -p` for one
backtrace, then time each ask and print its box, limit, the places taken up and whether a way was
found. The box says who asked.

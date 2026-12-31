---
title: A bot that chooses its stance by where its eyes are flips between stances for ever
date: 2026-12-24
scope: games/shooters_edge/games/rtcw/server/rtcw_match_bots.cpp
concepts: [crouch, stoop, reach, pliers, flip-flop, dynamite, tools]
---

An engineer stooped because standing eyes were too far from his dynamite; stooped eyes were near enough, so
the next frame he stood up, and never armed it. Decide from the origin plus the standing and the crouched
view heights, not from the eye of this frame. A bot that repeats itself may fail at a later step than the one
that looks wrong: the row blamed where the dynamite lay, and one line printed where the tool acts named it.

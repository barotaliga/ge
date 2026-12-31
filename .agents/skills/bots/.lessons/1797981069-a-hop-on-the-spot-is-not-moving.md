---
title: A bot stuck before a shut gate for good was hopping, which counted as getting on
date: 2026-12-22
scope: games/shooters_edge/games/rtcw/server/rtcw_tester.cpp
concepts: [stuck, hop, recovery, switch, toggle, gate]
---

The first thing a stuck bot tries is a hop, and its height counted as having moved, so the next
thing (looking again for a way) was never reached. In the air only the way over the ground counts.
The gate was shut because he had pressed its toggle twice: a switch pressed for a step is marked
tried at once, since what it sets going may take a while to show.

---
title: A bot with a scoped gun fires on how far the shot strays, not on a steady hand
date: 2026-12-22
scope: games/shooters_edge/games/rtcw/server/rtcw_tester_guns.cpp
concepts: [scope, sniper, sway, spread, aim, rtcw]
---

Waiting for the aim's spread to fall under a fixed number, the bot never fired: near by it was far
too strict, and the sway kept the number up. The stray at the enemy's distance is held against his
width instead, and the sway the rules add to the view is taken off the aim. On the move a scope is
of no use: he takes a gun for near by, and stands still for the scope.

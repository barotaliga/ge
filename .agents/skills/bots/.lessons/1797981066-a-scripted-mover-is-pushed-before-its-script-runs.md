---
title: A bot left behind by a block a script moves is the frame's order, not the bot
date: 2026-12-22
scope: games/shooters_edge/games/rtcw/server/rtcw_game_rules.cpp
concepts: [rtcw, mover, rider, script, frame-order, campaign]
---

In the second crypt the bot stood on a rising block and the block left without him. The script had
already put the mover at the path's place for this moment, so the push that carries riders had no
way left to go. The movers are pushed along their paths first, then the scripts run. When a rider
is lost, print the mover's place before and after each half of the frame before touching the plan.

---
title: Lift a thing's place to a body's middle before asking the bot map for its area
date: 2026-12-22
scope: games/shooters_edge/games/rtcw/server/rtcw_match_bot_goals.cpp
concepts: [bot-map, area, item, goal, unreachable, grenade, release]
---

A bot map's areas are where a body's middle fits, so an item at rest on a floor (or laid dynamite)
is in no area and reads as unreachable: ask again a body's half height up. Two more that make a bot
stand still over its goal: a thrown weapon goes on RELEASE, so the trigger is let go once the state
says it is in the hand; and a server that lets a client choose whether touching picks up
(`cg_autoactivate`) needs the bot's own user info to say yes.

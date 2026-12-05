---
title: A bot's player info goes in before it joins, or its first life misses it
date: 2026-12-05
scope: games/shooters_edge/bots/bot_seats.cpp
concepts: [addbot, bot-module, player-info, handicap, bot-call, q3]
---

A game whose `addbot` names a bot of its own roster (Quake III Arena: a name, a skill, a team, a
name to play under) reads the words through its row of the bots' module table (`call`) and seats
the bot through it (`seat`), so the player info is in place when the rules let it in. Connecting
by name and sending the info after (`rules.user_info`) let the first spawn run without it: a
skill 3 bot began its first life at 125 health instead of its handicap's 90. The info is kept on
the seat (`SeatBot::call`), so a bot seated again on new rules joins with it again. Rows without
the hooks keep novice, average or expert. A roster's names may carry the game's colour marks
(`^1A^2n...`): strip them before drawing a name in a lab picture.

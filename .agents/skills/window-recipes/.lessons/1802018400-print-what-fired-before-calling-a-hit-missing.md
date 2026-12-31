---
title: Know which weapon fired before you call its hit missing
date: 2026-12-25
scope: games/shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp
concepts: [rtcw, weapon, recipe, classic-remix, missing-effect]
---

In Return to Castle Wolfenstein `weapon <n>` takes the game's own weapon number (`rtcw_sp_weapons.hpp`),
not a slot of the borrowed game, and a weapon the player lacks is refused without a word: the one in
hand fires on. `give all` leaves out the FG 42, so number 5 (a borrowed shotgun) never came up, and
number 6 is the grenade launcher, which leaves no mark at once. Read the ammunition's icon on the bar,
or print the weapon where the rules fire it, before you look for a lost effect.

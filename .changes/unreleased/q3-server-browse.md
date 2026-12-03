---
type: Added
title: Quake III Arena servers show up in server lists
---

A Quake III Arena server run with `sesv +set fs_basegame q3` now answers the game's server list: its name, map, settings and each player's score and ping. Name up to five master servers in `sv_master1` to `sv_master5` and it reports to them when it starts, every five minutes, when it empties or fills, and when it closes.

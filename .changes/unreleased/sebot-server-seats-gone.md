---
type: Removed
title: Servers no longer seat shared bots of their own
---

Bots are their own program, `sebot`, that joins a server as a player. A server's `addbot` seats
only a game's own bots (Quake III Arena's, with its bot files) and remixed guests (`cr_bots`), and
says so otherwise; `sv_botnet` and `sv_botwhere` are gone (`sebot --net` and `--where` take their
place), and Quake III Arena's `addbot` without the game's bot files is refused.

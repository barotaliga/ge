---
type: Added
title: Master servers are kept once for every program
---

Each master server is a small file in `servers/masters` in the game's data folder, and the server browser, the CLI, the servers and the hub all read it. Masters you typed into `sb_masters`, `sb_hubmasters` and `sb_hubs` move there by themselves. A master is only asked for its servers unless its file says `announce 1`. `masters add` in the CLI adds one, and the hub's `--cfg-trace` says which file set a setting. A game can ship its masters, so a fresh install finds servers at once; `masters remove` switches one of those off, and an update brings new ones to everybody.

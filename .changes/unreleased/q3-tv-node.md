---
type: Added
title: A TV node for Quake III Arena that the game's own clients watch
---

`setv +set fs_basegame q3 --server=<host:port>` relays one of our Quake III Arena servers' broadcast with a delay, and `--demo=<file.ged>` plays a match a server recorded round and round. The game's own clients connect to the node as spectators and ride with a player: fire changes to the next one, `follow <slot>` picks one, and `say` reaches the other viewers (the `se-q3-tv` lab).

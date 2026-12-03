---
type: Added
title: Quake III Arena servers check game files and send missing ones
---

A Quake III Arena server run with `sesv +set fs_basegame q3` now checks that every player uses the same pk3 files as the server (`sv_pure 1`, the default; `sv_pure 0` turns it off), and sends a player any added pk3 the map needs that they do not have (`sv_allowdownload 0` turns that off). The game's own pk3 files are never sent.

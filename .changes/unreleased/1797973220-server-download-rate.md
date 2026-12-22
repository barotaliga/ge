---
type: Added
title: A server's own rate for a player who is downloading
---

`sv_download_maxrate` (also `sv_dl_maxrate`) caps what a Quake III Arena server sends a player while a file goes down to them, in place of `sv_maxrate`; the file is then paced by that rate alone. 0, the default, leaves `sv_maxrate` to hold.

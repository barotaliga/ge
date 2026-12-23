---
type: Added
title: Return to Castle Wolfenstein's servers check and send added maps
---

A multiplayer server for Return to Castle Wolfenstein now sends a player the added map packs he lacks and checks that his game files match its own, as the original's does. The game's own packs are never sent. `sv_pure 0` stops the checking, `sv_allowdownload 0` the sending, and `sv_download_maxrate` sets how fast files go.

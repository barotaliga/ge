---
type: Fixed
title: A game's rule set on a running server reaches the match
---

`timelimit 10` or `sv_gravity 400` typed on a running dedicated server's console, sent by rcon or
passed by a vote was kept by the console and never told to the match. It now takes effect at once,
as the same line in `server.cfg` does at the start.

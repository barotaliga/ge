---
type: Fixed
title: A server setting made with set can be changed while the game runs
---

A rule set in `server.cfg` with `set` (such as `set fraglimit 30`) could not be changed from the server's console afterwards: the console took the new value but the running game never heard of it. The dedicated server now passes the change on to the game before the next frame, in every game.

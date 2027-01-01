---
type: Changed
title: A server for a game in your own folder keeps its files in `se` too
---

When a game is played from a folder of your own, a dedicated server of it now keeps its recordings, accounts and logs in that folder's `se`, whether you start it yourself, from the game or with `secli host`. A `server.cfg` beside the game is still read, and then the one in `se`, which wins and is the one `secli server set` writes. Accounts a server kept beside the game before are copied in.

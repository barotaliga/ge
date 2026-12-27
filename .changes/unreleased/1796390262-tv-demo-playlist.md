---
type: Added
title: A TV node broadcasts a playlist of demos, and a link shares a moment
---

`setv --playlist=<list>` broadcasts a list of recordings (any format the game plays) one after another on a clock every viewer shares, so everyone who opens the channel sees the same demo at the same moment. A viewer can step off the broadcast and back: next, previous, shuffle, the playlist with any entry picked, and the demo player's own pause and seek; Back to live or a reload returns. The page's address follows what plays (`#demo=<hash>&t=<seconds>`), so the link in the address bar opens that moment. A hub lists such a node as a channel.
The TV plays 45 seconds behind the match by default everywhere (`setv --delay`, the relays, a server's `sv_tvdelay`).

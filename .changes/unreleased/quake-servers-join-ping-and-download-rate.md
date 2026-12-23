---
type: Added
title: Quake and Quake II servers can limit who joins by ping, and how fast files are sent
---
`sv_join_minping` and `sv_join_maxping` turn away a newcomer whose ping is out of the limits, told
what the server takes; spectators, VIPs, players on the server's own network and players coming back
are let in. `sv_download_maxrate` is the most bytes a second a player is sent while a file goes down
to them. All three are off by default. Quake III Arena servers had the same under their own names and
now take the join names too.

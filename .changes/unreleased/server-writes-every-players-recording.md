---
type: Added
title: The server writes every player's own recording
---

A QuakeWorld server with `sv_demo_pov 1` keeps, for each player who joins, the client recording his own program would have kept: every packet the server sent him and every command he sent, one file a player in the demo folder's `pov` folder. With nothing lost on the way the packets are his own recording's byte for byte. Client recordings exported from a server's replay file now carry each player's own commands from its commands track.

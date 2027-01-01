---
title: A live match on a local hub needs the hub's own master
scope: games/shooters_edge/hub engine/hub engine/server
concepts: sehub sesv sv_tvport sv_master hub_serve_master live watch-page sebot three-players
date: 2027-01-01
---

To see a real match of several players live in a hub's page, in any game: `sehub
--serve-master=27900 --master=127.0.0.1:27900`, `sesv +set sv_tvport <port> +set sv_tvdelay 3 +set
sv_master 127.0.0.1:27900`, `sebot connect ... --count 3`, then `/watch/127.0.0.1:<tvport>/1`.
Without the master the server is on the hub (asked by hand) and its broadcast is not: nothing but a
beat to a master names a server's TV port. `sv_master1` is the games' own list, not this one.

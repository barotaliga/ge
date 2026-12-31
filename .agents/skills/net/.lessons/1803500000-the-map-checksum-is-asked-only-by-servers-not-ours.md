---
title: A QuakeWorld join must bring a reader of the level's file: a public server checks the map's checksum and drops a 0, and our own server never asks
date: 2026-12-30
scope: games/shooters_edge/net/remote.cpp, games/shooters_edge/web/join.cpp, games/shooters_edge/games/q1/net/qw_client.hpp
concepts: [map-checksum, read-file, play-here, web-player, join, spectator, public-server, qw]
---

Play here loaded the map and was let go at once on public servers while every test against our own
server passed: with no `read_file` the client answers checksum 0, which only a server that checks
maps minds. Check a change to the join against the program public servers run, built beside the
checkout, not only ours. To stage it on one machine: `sehub --browse-server=<h:p>` (`--server` asks
the engine's own status, which a classic server never answers) with no `--games` (it hides the
forwarders), `--serve-master`, `sefwd --open --webtransport=... --master=127.0.0.1:27900`, and the
Play page's own web target, `shooters_edge_play`, not the viewer. In software the page's first
frames take minutes: raise the server's `timeout` or it drops the page meanwhile.
To prove the page's player moves without the picture, make `GPUQueue.prototype.submit` do nothing in
an init script: the page then runs at full pace, and a spectator on the server sees the walk. A page
that never leaves "signing on" over WebTransport and joins over the WebSocket is losing packets above
1150 bytes (`too_big` in `engine/webtransport/forward.cpp`).

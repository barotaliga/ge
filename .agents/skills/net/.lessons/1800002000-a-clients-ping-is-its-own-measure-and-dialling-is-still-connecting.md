---
title: A Quake III client's ping is its own measure, and a route being dialled is still connecting
date: 2026-12-03
scope: games/shooters_edge/q3/net/q3_net_client.cpp
concepts: [ping, snapshot, player-state, lagometer, forward, dial, route, stage, dropped]
---

Two things a forwarder lab showed that a straight join on a network with no delay hid:

- **A snapshot's player carries no ping on the wire.** The server works one out for its
  scoreboard, but the field is not among those sent, so a client that reads
  `newest.player.ping` reads 0 for ever. The client measures its own: from the newest of its
  messages whose last move the snapshot's player has run (`command_time`) to that snapshot's
  arrival (`Q3ClientEnd::ping_ms`). A network without latency gives 0 either way, so a test or
  lab of anything that shows a ping needs a link with a delay.
- **While a route is dialled the game's end is idle**, and the shared stage of an idle end is
  "dropped": the window said "dropped by" before the route had answered, and the refusal's
  words, which came later, were never said. A join that is dialling reports the connecting
  stage.

`ForwardStats` counts `routed`, `refused`, `bytes_in` and `bytes_out`; it has no datagram
counts by direction.

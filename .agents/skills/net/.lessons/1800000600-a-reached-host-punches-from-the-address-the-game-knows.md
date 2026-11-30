---
title: A reached host's punches come from the address the game knows it by
date: 2026-11-30
scope: engine/net/tunnel.cpp
concepts: [tunnel-reach, reach, punch, foreign-datagrams, nat-traversal]
---

A tunnel opened by `tunnel_reach` hands the game its node's foreign datagrams, the same as any
client tunnel. But the host's punches (reach.hpp) come from the host's public address, which is the
address the browser listed and the game connected to. The QuakeWorld client took a punch for a
packet of its channel and dropped the connection with "unknown message id 241". So while the node
stands, a reached tunnel drops every foreign datagram from the host's addresses, and every one from
the rendezvous; the host is heard only through the node. Once the tunnel has failed, plain
datagrams flow again for the classic fallback. Held by
`tests/shooters_edge_qw_game_test.cpp` `classic_game_behind_a_router_is_joined_through_the_rendezvous`.

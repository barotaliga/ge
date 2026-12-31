---
title: Measure a carried game's bytes on the socket, and suspect the pump rate before the traffic
date: 2026-12-02
scope: engine/net/tunnel.hpp, engine/net/connection.cpp, games/shooters_edge/games/q3/net/q3_host.hpp
concepts: [tunnel, node, ack, pump-rate, flush, bytes-a-second, native-link, socket-counters]
---

A game carried in the node's tunnel is measured on the outer transport's `received_bytes` and
`sent_bytes`, never on the game end's own counters, which see only the game's datagrams. When the
link costs several times the game it carries, change the loop's step before anything else: if the
bytes follow the step (halved pumps, halved bytes) the cost is the node's own packets, an
acknowledgement owed for every packet taken, an acknowledgement alone included, so two ends that
flush every pass answer each other every pass. A game's host cannot fix that by sending less. Say
the pump rate beside every bytes-a-second number of a carried game. To offer the link without a
new packet kind, add a word to the game's own handshake that a stock program ignores, and check
that against the stock program itself.

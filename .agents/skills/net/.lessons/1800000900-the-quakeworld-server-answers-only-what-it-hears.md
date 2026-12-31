---
title: The QuakeWorld server sends a client a frame only after hearing from it
date: 2026-11-30
scope: games/shooters_edge/games/q1/net/qw_server.cpp
concepts: [native-moves, heard, frame-rate, replication-inputs, quiet-classic]
---

The QuakeWorld server writes a client's frame only when `c.heard` is set (set on each classic
packet, cleared in `send_frames`), so its output rate follows the client's packet rate. When the
moves moved onto the node's inputs and the window's classic datagrams went quiet (at least 20 a
second), the server's bytes out fell from 26 to 8 kB/s and the prediction lagged: nothing was
wrong but the frames' rate. A move taken from the node sets `heard` too (`take_native_move`).
Any change that moves traffic off the classic road has to keep what the classic road's arrival
used to trigger. Seen in se-net's `out-bytes-per-s`, held by
`the_player_s_own_moves_are_predicted_where_the_server_later_puts_him`.

---
title: The original's own recordings prove a game's field tables, by writing each message again
date: 2026-12-19
scope: games/shooters_edge/rtcw/server/rtcw_delta.cpp
concepts: [records, delta, field-table, rewrite, recording, demo, change-vector, records-struct]
---

A game's tables are proved by recordings made with the original, not by round trips of our own
records: record in the reference (`agentshot --cmd "set g_synchronousClients 1" --cmd "record x"`,
the server refuses to record without it), read every block with `DemoReader<Records>` and write it
again with `rewrite_server_message`. Every message that reads with `news.unchanged_sends == 0`
must come back byte for byte; on Return to Castle Wolfenstein all 2247 such messages of three
recordings did, in both releases. Compare only the bits our writer wrote (`w.bit`): the original
leaves junk in the last byte's unused bits, which made every message look different at first. A
game whose releases differ on the wire keeps one record type and one `Records` template over the
release (`RtcwRecords<RtcwRelease::kSingle>`), each instantiated in the one file. Keep the
recordings in the project files, never in the tree.

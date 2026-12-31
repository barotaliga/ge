---
title: A crowd joining at once finds the packet limit two players never do
date: 2026-12-23
scope: games/shooters_edge/games/q2/net
concepts: [payload, 1400-bytes, overflow, dropped, join, reliable, splice, native-entities, max-block]
---

A classic client reads at most 1400 bytes after the header, whatever the channel can carry. A frame
that fits for two players overran it when 16 joined in one second: the entities written back into the
frame, what our server tells beside it, and one long reliable message each went past, and 13 of 16
were dropped. Size what goes beside the frame first, give the frame the room left, and let an entity
without room wait a frame. Test a wire change with a full server joining at once
(`q2_a_crowd_joining_at_once_is_kept_and_catches_up`), not with two clients.

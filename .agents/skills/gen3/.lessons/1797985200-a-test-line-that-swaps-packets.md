---
title: A fault of a line that swaps packets shows only when the pair is stepped finer than the swap
date: 2026-12-23
scope: tests/gen3_client_end_test.cpp
concepts: [reorder, jitter, pieces, game-state, near-client, piece-gap]
---

The pair the end tests share steps 50 ms at a time and hands every datagram over at once, so pieces
never swap and no pacing fault can show. Give each datagram its own arrival time, step the server a
pass (5 ms) at a time, use a private address (a near client is not paced) and a game state of ten
pieces. Clients this near were sent a level again and again, each time lost whole. Run the case with
no jitter beside it: the fix must not slow the line that keeps its order.

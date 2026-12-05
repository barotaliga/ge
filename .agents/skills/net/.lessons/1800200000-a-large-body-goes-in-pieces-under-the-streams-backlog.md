---
title: A body larger than a TCP stream's backlog is refused whole by tcp_send_bytes; queue it in pieces as the backlog empties
date: 2026-12-05
scope: engine/net/http_fetch.cpp, engine/net/tcp_socket.hpp, engine/hub/http.cpp
concepts: [tcp-backlog, stream-backlog, tcp-send-bytes, http-post, expect-continue, upload, demo-master]
---

`tcp_send_bytes` returns false, queueing nothing, when the bytes would put the stream past
`kStreamBacklog` (256 KiB). A test's small POST passed and the lab's 0.65 MB recording hung:
the hub sat with the head alone until its stall timer closed the connection, and the sender
reported "Transferred a partial file". The fetch now keeps a held-back body's offset
(`body_at`) and tops the stream up each step (`push_body`), 32 KiB at a time while the backlog
has room; over TLS each piece's wire is taken and queued at once. Check the return of every
`tcp_send_bytes`, and give any upload test a body well over 256 KiB (the `hub-upload` lab's
loopback upload holds it).

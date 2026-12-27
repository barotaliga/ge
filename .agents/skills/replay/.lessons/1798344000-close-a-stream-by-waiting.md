---
title: Close a stream by waiting for the other end, or its last pictures are never known to arrive
date: 2026-12-27
scope: engine/broadcast/stream.cpp, engine/broadcast/trial.cpp
concepts: [stream, rtmp, close, socket, trial]
---

`Link::unsent() == 0` says the line took the bytes, not that they came: the last quarter of a second is
in the socket. The trial's pretend line has a buffer for the same reason, and it was what showed it
(every run lost its last few pictures). The stream says goodbye and waits up to a second for the
server to hang up. Anything measured by "what the socket took" (the throughput, the queue's age) is late by
that buffer too, which is why it is held to 256 KB.

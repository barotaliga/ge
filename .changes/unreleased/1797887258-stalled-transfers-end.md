---
type: Fixed
title: a stalled download or upload no longer hangs for good
---

A server's web files, a hub's pages and an upload each kept waiting when the other side stopped reading, so a few such clients could use up every place. They are let go after a while now. Large downloads sent in chunks are also read once instead of again at every packet, a server's early word before its answer no longer ends a download empty, and a server with more than a thousand open files no longer trips over its own sockets.

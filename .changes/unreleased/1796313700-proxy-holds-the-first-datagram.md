---
type: Fixed
title: The near proxy passes on a datagram sent while its session opens
---

`engine/hops/proxy`'s near proxy holds the newest datagram a client sends before its session with the far proxy is open and sends it the moment it opens, so a game that repeats its first request only every few seconds no longer joins that much later through a proxy.

---
type: Changed
title: A Shooter's Edge server's frame costs a quarter of what it did
---

The server remembers which part of the map each point it tests for visibility lies in, instead of walking the map's tree for both ends of every client-and-entity pair. On dm3 with bots, a 16-player server's frame falls from 1.3 ms to 0.3 ms, and one core holds about 41 such servers instead of 10. What each player is sent is unchanged.

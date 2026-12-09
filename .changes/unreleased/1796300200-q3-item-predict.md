---
type: Added
title: Quake III Arena's pickups run ahead of the server
---

In Quake III Arena an item the player runs over vanishes and is heard at once, before the server's word of it comes back, and a weapon picked up is in hand straight away, as the game does with `cg_predictItems 1` (the default). One's own team's flag is never taken ahead. `cg_predictItems 0` waits for the server.

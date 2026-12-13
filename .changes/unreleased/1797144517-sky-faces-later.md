---
type: Changed
title: A map's load need not build the stars' and moons' maps
---

`Sky::faces_later`, set before `create_sky`, leaves the stars' map, the moon's and the other moons'
(the sky pass's group 1) for `create_sky_faces`, so a look that never draws the sky pass (the
classic one) never builds them while a map loads: 128 ms of a classic Quake load in the container.
A game with it set calls `create_sky_faces` before its first `encode_sky`; until then the sky pass
draws nothing.

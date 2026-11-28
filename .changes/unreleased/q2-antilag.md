---
type: Added
title: Lag compensation on our server of Quake II
---

Our own server of Quake II now has Quake's lag compensation: with `sv_antilag 1`, a player's bullets and railgun hit the others where that player saw them on screen, so a hit on a high-ping connection counts as it looked. It is off by default, as on Quake's server, and `sv_antilag_exact` works the same way.

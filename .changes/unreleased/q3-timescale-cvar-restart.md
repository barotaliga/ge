---
type: Added
title: Quake III Arena's server tells its timescale and takes cvar_restart
---

A Quake III Arena server tells its clients the game speed (`timescale`) in the system info, so
their clocks follow it, and `cvar_restart` is the console's `resetall` under the game's own name.

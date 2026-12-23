---
type: Added
title: Lag compensation on Quake III Arena servers, and cover that counts
---

A Quake III Arena server can turn on `sv_antilag`: hitscan shots and the gauntlet then hit players where the shooter saw them, up to `sv_antilag_max` milliseconds back. It is off unless you set it, and a player opts out with `cl_antilag 0`. The new `sv_antilag_cover` spares anyone who has reached cover since: on in Quake III Arena, off in Quake and Quake II servers unless you turn it on. On a Quake II server `sv_antilag` now goes back to the very frame the shooter saw (it stopped a tenth of a second short), and pings count that tenth too.

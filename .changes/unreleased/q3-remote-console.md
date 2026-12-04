---
type: Added
title: Quake III Arena's remote console and reserved slots on the dedicated server
---
A Quake III Arena client's `rcon` now reaches our dedicated server: set `rconpassword` (or
`rcon_password`) and the line runs on the server's console, its words sent back. New server
settings: `sv_privateclients` and `sv_privatepassword` keep slots for players who join with the
private password, and `sv_maxrate` caps every client's rate.

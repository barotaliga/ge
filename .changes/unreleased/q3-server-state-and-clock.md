---
type: Added
title: Quake III Arena server state settings and the clock's end
---

A Quake III Arena dedicated server tells a browser its ping limits when they are set, writes `sv_mapchecksum`, `sv_running` and `sv_paused` itself, takes `sv_padpackets` to test players' rates, and starts its clock over on the next map before the clock could run out (after about 21 days on one run). A player may set `net_qport` to name the connection's number. Started with `--mod=<folder>`, the server plays that folder over the base game and tells clients, so the original game's client switches to it and fetches the packs it lacks.

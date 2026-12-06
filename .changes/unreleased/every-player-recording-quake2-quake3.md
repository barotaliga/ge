---
type: Added
title: Every player's own recording on Quake II and Quake III Arena servers
---

`sv_demo_pov 1` now works on Quake II and Quake III Arena servers too: the server writes each player's own client recording (`.dm2`, `.dm_68`) into the demo folder's `pov` folder, as if each had typed record as he joined. With nothing lost, every message in it is the one his own recording holds, byte for byte (a Quake III Arena player's file is his own whole). Each file is packed for the demo master when it closes.

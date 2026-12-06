---
type: Added
title: Training rows from a server's own recordings, every player's
---

A server's own recording (`.ged`) made with `sv_demo_inputs 1` now gives the bots' net every player's training samples, not only one recorder's: each player's commands are paired with his place in the frame before, for Quake, QuakeWorld, Quake II and Quake III Arena. `secli bots train` takes a QuakeWorld server's recordings beside client recordings.

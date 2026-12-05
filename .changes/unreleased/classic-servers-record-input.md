---
type: Added
title: Quake, QuakeWorld, Quake II and Quake III Arena servers record what every player pressed
---

Every classic game's dedicated server now hands its players' commands to the recorder, so a match it records (`record`, `sv_autorecord`, the TV broadcast) keeps each player's buttons, view angles, moves and weapon or impulse, command by command, as the server ran them. `secli replay inputs <file>` lists them with each game's own button names; `sv_demo_inputs 0` leaves them out.

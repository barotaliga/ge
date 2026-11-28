---
type: Fixed
title: A game's own aliases stay out of the shared config
---

The aliases a game defines in its defaults (Quake II's demo loop and `newgame`) were saved into the config every game shares, so one mission pack's demo loop replaced another's and Quake carried Quake II's. Only the aliases you make or change are saved there now.

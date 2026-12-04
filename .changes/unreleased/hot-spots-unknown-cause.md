---
type: Fixed
title: A hot spot file says `unknown` when a recording does not show who killed a player
---

`secli hotspots build` and `sv_hotspots` wrote a death as `world` (no player did it) whenever the killer could not be placed, which a recording made by one player often cannot. Such a death is now `unknown`; `world` is kept for recordings of every player. `secli` also takes `--fs_basedir_q3` for a Quake III Arena install.

---
type: Changed
title: Hot spots read Quake III Arena recordings' kills, and draw over its maps
---

`secli hotspots build` and `sv_hotspots` now take a Quake III Arena recording's kills and deaths from the game's own death notices (who, whom and with what), and the pictures are drawn over a Quake III Arena map; `secli` takes `--fs_basedir_q3` for the install. A death whose killer a recording does not show is now written as `unknown` (or `player` when the game said a player did it), no longer as `world`, which is kept for deaths no player caused.

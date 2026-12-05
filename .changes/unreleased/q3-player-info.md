---
type: Added
title: "Quake III: the player's info as the game sends it (UnnamedPlayer, rate 3000, head and team figures, item prediction) and a dedicated server that sends no files unless told to"
---

The player's info carries Quake III's own defaults and keys, so its servers read the head, the team figure and item prediction a player chose; a dedicated server sends a pack only under `sv_allowdownload 1`.

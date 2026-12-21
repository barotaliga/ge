---
type: Fixed
title: Quake III's BRIGHTNESS row works again
---

SYSTEM SETUP's DISPLAY page showed BRIGHTNESS dimmed at 0.0 in Quake III Arena. The row is the game's own r_gamma, which reads one over our gamma, and the menu could not find a setting under a game's spelling with values of its own. Such rows now read, write and reset through the setting under them, in the game's values.

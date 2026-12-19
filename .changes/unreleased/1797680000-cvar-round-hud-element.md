---
type: Changed
title: Shooter's Edge's HUD is placed with hud_element (cvar round)
---

Shooter's Edge's HUD elements are now moved, sized, faded and hidden with `hud_element <id> <property> <value>` (for example `hud_element team show 1` for the team overlay or `hud_element frags anchor top_left`), and `hud_save`/`hud_load` keep a whole layout. The per-element settings (`hud_<id>_show`, `hud_<id>_x` and the like) are no longer registered by the game.

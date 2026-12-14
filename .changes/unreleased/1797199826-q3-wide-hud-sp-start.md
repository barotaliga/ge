---
type: Fixed
title: Quake III's single player starts the arena picked, and its HUD keeps its shape on wide screens
---

FIGHT on a Quake III single-player arena starts a fresh server on that arena with only its own bots, instead of changing a server that was already running (which could leave the window on the map before and the earlier match's bots in the arena). On a wide screen the HUD keeps its proportions, each piece held to its edge of the screen or the middle (`cg_widehud 1`, the default; `0` stretches it as the original did), and a mod's own HUD such as Team Arena's is drawn unstretched in the middle.

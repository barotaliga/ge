---
type: Added
title: A Quake III Arena mod's own HUD and menus run in Shooter's Edge
---

A Quake III Arena mod folder that ships its own client game (`vm/cgame.qvm`) now has it run beside our client, as a mod's own rules already run on the server: it reads the server's snapshots and commands (from a game joined or a recording played), and its own status bar, crosshair, scores and messages are drawn with the game's pictures in place of ours. A mod that ships its own menus (`vm/ui.qvm`) has them shown in place of ours: they take the keys, the typed text and the mouse, run their commands in the console and bind the player's keys. Without such a mod our HUD and menus are unchanged. The game's own client game and menus from its packs run the same way in the `se-q3-cgame` and `se-q3-ui` labs.

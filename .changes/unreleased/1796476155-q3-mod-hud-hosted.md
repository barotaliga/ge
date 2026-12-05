---
type: Added
title: A Quake III Arena mod's own HUD runs in Shooter's Edge
---

A Quake III Arena mod folder that ships its own client game (`vm/cgame.qvm`) now has it run beside our client, as a mod's own rules already run on the server: it reads the server's snapshots and commands (from a game joined or a recording played), and its own status bar, crosshair, scores and messages are drawn with the game's pictures in place of ours. Without such a mod our HUD is unchanged. The game's own client game from its packs runs the same way in the `se-q3-cgame` lab.

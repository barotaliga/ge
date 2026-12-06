---
type: Added
title: Quake III Arena's team overlay
---

Quake III Arena's HUD now draws the team overlay that `cg_drawTeamOverlay` (and the game options' DRAW TEAM OVERLAY row) asks for: in a team game, a row for each team mate with his name, the place he is at, his health and armour tinted by how hurt he is, his weapon and his powers, in the upper right, above the scores, or above the pickup. The game tells the server whether to send that list (`teamoverlay`), and the list is read from games and recordings alike.

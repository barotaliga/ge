---
type: Added
title: Quake III Arena's single-player arenas and the winners' stand
---

A Quake III Arena single-player level now plays as its arena describes: the frag and time limits it names (10 frags when it names none) and its bots, joining a couple of seconds in at the ladder's skill (`g_spSkill`). The arenas and bots come from the packs' `scripts/arenas.txt` (or `g_arenasFile`) and every `.arena` and `.bot` file. When the match ends the first three stand on the winners' stand in front of the view, the winner gestures and taunts (`abort_podium` cuts it short), and the person's results are reported for the menu. `g_podiumDist` and `g_podiumDrop` place the stand.

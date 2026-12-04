---
type: Added
title: A frag feed and a team overlay on the HUD, and a see-through status bar
---

`hud_fragfeed_show 1` shows the last deaths as short lines (killer, weapon, victim) at the top left, and `hud_team_show 1` a table of your team at the bottom right: each teammate's place, health, armour, best weapons ("RLG": the rocket launcher and the lightning gun both) and rounds. A server tells its players of their teammates only with `sv_teaminfo 1` (off by default); spectators, TV and recordings always see every player, and a competition ruleset (`ruleset smackdown` and the others) hides the table while you play a match. Both work in Quake, QuakeWorld and Quake II, on our servers and in recordings, and move like any HUD element (`hud_fragfeed_anchor`, `_x`, `_y`, `_scale`; `hud_team_*`). `hud_sbar` (QuakeWorld's `cl_sbar`) now takes any value from 0 to 1: under 1 the classic status bar's panels are see-through over a full-height view.

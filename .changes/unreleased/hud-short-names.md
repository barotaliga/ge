---
type: Added
title: Short names on the HUD: a clan's tag cut from players' names
---

`hud_names_short 1` leaves out the front two or more of a team's players share (its tag, up to its last mark: `[sa]razor` and `[sa]bps` read `razor` and `bps`) on the frag feed, the team overlay and the watching line, in every game. `hud_names_prefixes "[sa] koff."` cuts the tags you list from any name. Both are off until set; QuakeWorld's `r_tracker_name_remove_prefixes` and `hud_teaminfo_name_remove_prefixes` are spellings of the list.

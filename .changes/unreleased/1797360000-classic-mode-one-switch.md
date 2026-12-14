---
type: Changed
title: Classic mode (vid_classic) is the one look switch and disables every modern setting
---
`r_look` is gone: `vid_classic` picks the classic or the modern picture (r_quality 0 turns it on), so there is one look switch, not two. Classic mode now also holds the modern settings outside the quality levels (ray tracing, the far land, figure shadows, the arrival tint, gibs, the held weapon's breath and every strength knob), and a change to any held setting is refused with "Classic mode (vid_classic 1) has disabled r_bloom. Type vid_classic 0 to turn classic mode off." A modern setting is marked where it is registered (`classic_mode`), so a new one is held with no extra code; the new `variables` skill says how to add a setting the games' way.

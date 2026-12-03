---
type: Added
title: Quake III Arena's models are drawn in the map's fog, at a level of detail each view picks
---

A Quake III Arena model that is not the map (a figure's part, a weapon, an item) is now drawn in the fog volume it stands in, as the game's own renderer drew it; each of a frame's views (its own, and the one through a portal or a mirror) picks the model's level of detail by its own eye; and a surface that a figure's skin file leaves out takes the stand-in picture. Against the game's own frames a figure in q3tourney5's fog goes from 91.6% to 99.5% of pixels within 4 levels (`q3-look` lab, `--figure-fog`, `--view-levels`). The game itself does not draw these maps yet.

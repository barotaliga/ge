---
type: Changed
title: One body for the dead, and better skeletons for players nobody marked
---

`ge::ragdoll` keeps one kind of body, the jointed solids of `corpse.hpp`; the older one of points and distances (`Body`, `Shape`, `Fit`, `Skin`) never left this repository and is gone. A game's sweep now comes from `ragdoll/world.hpp`. `part_tree` reads the rigid parts and joints out of a model's frames, and `draft_human` puts a joint where its two parts really turn, so Quake II's male and cyborg players, who move alike, now get the same neck.

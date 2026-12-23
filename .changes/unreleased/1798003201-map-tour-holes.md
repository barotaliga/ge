---
type: Fixed
title: The map comparison no longer mistakes a map's own holes for missing walls
---

`games/shooters_edge/labs/original_tour.sh` wipes the original game's frame at each spot, so a place where a map has nothing to draw is black in both pictures instead of showing the spot before.

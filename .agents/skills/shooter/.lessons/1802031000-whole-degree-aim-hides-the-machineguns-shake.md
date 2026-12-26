---
title: Quake II cuts a shot's aim to whole degrees, which hides much of the machinegun's shake
date: 2026-12-26
scope: games/shooters_edge/q2
concepts: [q2, whole-degrees, aimfix, turned, machinegun, spread, gun-range]
---

- The cut is toward zero for pitch and yaw apart, after the shake is added: level, the machinegun's
  small shake to the left is cut away and only that to the right shows. A range that expects the plain
  spread is wrong, not the gun; run it off-axis too (`gun-range-q2 --aim=2.6,4.7`).
- A host of the lent weapons does the cut in `turned` (`q2_whole_axes`); `aimfix 1` leaves it out.

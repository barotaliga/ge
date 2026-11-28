---
title: A node at a shut door's rim keeps its ways out, and a toggle in one binary beats a hunch
date: 2026-11-28
scope: plugins/shooterbots/way_through.cpp, plugins/shooterbots/way_hands.cpp
concepts: [way-link-in-box, shut-door, wall, rim, crossings, hopeful, boss1, a-b-toggle, chaos]
---

- The shut door's links (`way_init`'s gates) were every link with a point inside the door's box
  grown by the player's box, its ends counted. A node 4 units into that margin (boss1's, at the
  wall before the lift, the nav built without the wall) then had every link out shut, the way
  away from the wall too: from it he reached nothing, stood idle, the hopeful spell took the
  wall for open, and he walked back into it, for the rest of the map. The ends no longer count
  (`way_link_in_box`); a link through the wall still has its middle inside.
- A finished map that "regressed" on main may be chaos: one change upstream reorders the plan's
  near-ties (which of two buttons first) and a latent stall shows. Before blaming a commit, print
  the plan's state at the stall (the node he stands on, its links and why each is shut).
- Tried and not landed: a ledge guard that looks a quarter second ahead and holds a frame off the
  ground (fixed mine4's trench fall, but changed biggun's route enough to lose its 22 s race), and
  Quake II air steering that matches the velocity to the landing (got biggun nearer the exit but
  cost boss2 its exit). Each map's outcome moves with any change: judge a change on several maps,
  each against the same binary with the change toggled off by an environment variable.

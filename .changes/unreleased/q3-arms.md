---
type: Added
title: Quake III Arena's weapons and items as data and steps
---

`games/shooters_edge/classic` has Quake III Arena's weapons (`q3_arms.hpp`: every weapon's and missile's row, the muzzle, bullet spread, the shotgun's seeded pattern, missiles launched and bounced), its trajectories (`q3_trajectory.hpp`), its body (`q3_body.hpp`: damage, the push, armour, blasts, pickups and their return times, regeneration) and its map items as shared roles (`q3_item_roles.hpp`). They are held to a table written by the game's own code over 6,131 recorded cases, and the `q3-arms` lab charts the shot patterns, a grenade's flight, blast damage and the rocket jump. Nothing plays them yet; the game's rules follow.

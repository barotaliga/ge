---
type: Fixed
title: Quake III Arena's players no longer freeze at a wall under another game's physics
---

With `cr_physics q1` or `q2` in Quake III Arena, a player who ran or hopped along a wall could stop dead there for good: Quake's and Quake II's collision may leave a player's box a hair inside a wall, and nothing moved it out again. He now steps out at once. Quake III Arena's own movement is unchanged.

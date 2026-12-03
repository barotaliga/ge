---
title: A body that wears another game's physics needs that game's rules round the numbers; run every pairing side by side to find them
date: 2026-12-02
scope: games/shooters_edge/classic, games/shooters_edge/profiles
concepts: [cr-physics, feel, pairing, jump, landing-pause, water-acceleration, collision-set, remix]
---

Quake III Arena's body was first told the other games' physics as numbers (speed, friction,
accelerations, the swimmer's share) and their collision as a set. The lab of nine pairings showed
three lines leaving the others: its jump sets the rise to 270 where the other two add to a rise
still carried, its landing timer holds no jump back where Quake II's does, and its pull in water
is 4 where theirs is 10. None is a number in a table of speeds; each is a rule of the body, and
each became a switch of the feel (`Q3Feel::jump_adds`, `land_pause_ms`, `water_accelerate`) with
the game's own value the default, so its golden holds. When a game joins `cr_physics`, add its
rows to the lab first and read the charts: a body's missing rule is the line that leaves.

---
title: A followed way that is lost is explained by lining his places up with ours
date: 2027-01-01
scope: games/shooters_edge/client/demos/demo_controls.cpp
concepts: [controls-follow, controls-cut, lost-way, server-rounding, stale-view, teleporter]
---

Print the file's `player` lines beside the log's `at` lines at the same times, and read the first
one that differs. His speed drops to nothing and ours does not: he ran into someone. His height
leaps at 500 up and ours does not: a rocket jump. He is 700 units on in a quarter of a second: a
teleporter. Our yaw differs from the first step: the window had not yet heard the turn its own match
gave him, and steering by the old one turned him twice (`look_in` in `main_controls.cpp`). Velocities
equal to the digit while the places part by a sixteenth of a unit a command: that server rounded
positions down, and nothing here is wrong.

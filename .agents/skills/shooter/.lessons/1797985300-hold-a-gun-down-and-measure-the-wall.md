---
title: A weapon's faults show on a wall, held down for seconds, not in a test of one shot
date: 2026-12-23
scope: genres/shooter, games/shooters_edge/q1, games/shooters_edge/q2, games/shooters_edge/q3
concepts: [gun-range, spread, rate-of-fire, muzzle, command-length, compare-original]
---

Every shot function had a passing test, and yet Quake's nailguns lost 4 shots in 100, its grenades
left 14 units too high and Quake II's machinegun sprayed too narrow.

- A gun paced by "next shot at now + 0.1" loses the wait for its command every time. A shot fired late
  counts from when it was due while the trigger stays down.
- Kick tips the view and, for some guns, the bullets too: check both.
- Fire the original with a turned aim (2.6, 134.7) as well as a level one: Quake II cuts a bullet's aim
  to whole degrees, which a level aim hides.
- Take a missile's line back to its start before comparing it: it has flown 50 ms when first seen, and
  a grenade has fallen.

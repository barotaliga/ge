---
title: A whole route names way 0 where it stands in an area two clusters share, so follow it by asking again
date: 2026-12-23
scope: kits/gen3/bot_walls.cpp, kits/gen3/aas_route.cpp
concepts: [route, cluster, portal, bot-map, wall, door]
---

- `bot_wall_on_way` walks a route area by area. In a cluster portal the router's answer for a far goal has
  a time and no way; the walk ended there and the wall behind it was never met. Ask for the way to the next
  area then, and test a walk along routes on a real map, whose portals a hand-made test map lacks.
- Walls that stand at the same time each hold their own ground. Mark an area for the wall whose place it is
  in, not for every one whose marks touch it: a wall this match leaves out had shut a door's ground for good.

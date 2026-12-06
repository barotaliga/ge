---
title: A bot map's areas from the built space: cut floors from drops, join convex rooms, fold the tree
date: 2026-12-06
scope: games/shooters_edge/q3/server/q3_botmap_areas.cpp
concepts: [bot-map, aas-build, botmap, areas, gravity-cut, se-q3-botmap, m83c]
---

- Each open leaf is a room and each portal a pane facing into its first room; a pane onto solid is
  a wall, a floor when its normal into the room is steeper than 0.7. A pane between two open rooms
  whose normal into the upper one points up is a drop: never join a room holding a floor with one
  holding a drop, and cut a room that holds both with an upright plane through an edge between
  them, scored by how few panes it splits.
- Keep a room's fork and side (`hung`) while cutting and joining, so the tree folds at the end:
  a fork whose both sides reach one room becomes that room, then the tree is written breadth
  first from node 1 (node 0 is solid).
- The shipped q3dm17 bot map also has big grounded areas on the floor of the sky box under the
  void: a floor there is right, not a leak. Draw the shipped areas the same way (`shipped-areas`)
  before calling a big floor a fault.
- Built areas outnumber the shipped ones about 1.5 to 1 (q3dm17 4099 to 2778), mostly ducked-only
  rooms under low ceilings; the grounded flag agrees at 90% of the shipped areas' middles.

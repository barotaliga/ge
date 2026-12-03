---
title: A box placed exactly on a floor is in the solid by the position test: lift it before asking
date: 2026-12-02
scope: genres/brush/trace_q3.cpp, genres/brush/labs/collision_view.cpp
concepts: [trace, position-test, start-solid, spawn, slice, lab]
---

By Quake III's rules a box touching a brush's plane (distance 0) counts as inside it, so a
player's box put at a start's own origin (24 over the floor, the box reaching 24 down) answers
`start_solid`. A game puts its player 9 units over the start and lets it fall; the `bsp` lab's
collision view slices there (`at - 22 + 9`). The first draft sliced at the origin and drew every
room of q3dm6 and q3dm17 as solid. Anything that asks "can a box stand here" on a map's own
points (a nav, a spawn check, a lab) lifts the box first or sweeps it down from above.

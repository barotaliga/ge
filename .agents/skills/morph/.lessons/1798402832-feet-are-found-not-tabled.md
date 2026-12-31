---
title: A model's feet are found from its frames, never listed by model
date: 2026-12-27
scope: kits/morph/feet.hpp, genres/shooter/footfalls.hpp, games/shooters_edge/client/figures/figure_boxes.cpp
concepts: [feet, step, gait, frames]
---

A step, a footprint or a puff of dust needs which foot is down and where. `find_feet` reads it off
any mesh whose frames keep their vertices: the points that come near the floor in a third of the
standing frames, left and right by where they keep. It holds for the players, the monsters (a dog
has four) and the borrowed models of all three games without a table. Two traps: death frames lie
down and must be left out (only frames near the usual height are read), and a model's lowest point
is not where it stands, since a running figure lifts its feet: ask `stands_at` for the floor.
`step_footfalls` turns the poses into one event a landing; add what a step does by reading that
list, not by watching frames again.

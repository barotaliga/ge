---
type: Changed
title: QuakeWorld recordings play on a steady clock, each player on their own
---

A QuakeWorld client recording stamps its frames on a coarse clock, and its players move on their own commands rather than the frames'. A played recording now evens the frames' times out and draws every player at the time they had really moved to, read from their velocity, so other players and the view run at an even pace instead of racing and stalling from frame to frame. `demo_lerp 1` keeps the straight line by the frames' own times.

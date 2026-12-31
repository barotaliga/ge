---
title: A figure's speed is read off its place, never off its box
date: 2026-12-31
scope: games/shooters_edge/client/figures/figure_box.hpp, games/shooters_edge/client/world/passing_flames.cpp
concepts: [figure-box, velocity, place, animation, wind, passing-body]
---

A running figure's arms and weapon move its box a hand's breadth a frame: at 60 frames a second that reads
as metres a second from a man who stands still. `FigureBox::place` is where the game says the thing is; take
the difference of that. Anything that asks for the drawn boxes near something new widens the `near`
predicate in `world_draw.cpp`, and only takes what is near: each figure asked for is posed on the CPU.

---
title: A rate read once is a moment; a switch that costs the player needs several readings and an early second look
date: 2026-12-23
scope: engine/loop/made_frames.hpp
concepts: [frame-generation, made-frames, hysteresis, shown-rate, mac-run]
---

Frame generation started on two readings of the game's own rate taken while the view began to
turn (88 a second in a game that draws 120) and kept that figure for 40 seconds, because the
display held the made pairs at 60 and so nothing contradicted it. A unit test over a steady model
could not see it. Model the slow moment too: a few slow seconds, a load, a stretch that ends just
after the start. Ask for several readings in a row, and look again within seconds of switching.

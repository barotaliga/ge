---
title: An effect made by chance is compared over eight moments, at a player's frame time
date: 2026-12-23
scope: games/shooters_edge/rtcw/client/, games/shooters_edge/rtcw/labs/gpu_se_rtcw_level_lab.cpp
concepts: [flamethrower, lightning, random, frame-time, agentstep, se-rtcw-level, before-after]
---

One frame each said two false things: that the coils' bolts were gone (chance) and that a flame filling the
view was a fault (the original does it too). Draw eight moments (`--seconds` 3, 3.15, ...) before and after.
Effects that depend on the frame's length need the same one in the original: at `-agentstep 50` its flame at a
wall stays small, at 10 it is a big oval, at 16 it fills the view. `se-rtcw-level` steps 50 ms a frame.
`--use=<name>` on a source that is on from the start turns it off.

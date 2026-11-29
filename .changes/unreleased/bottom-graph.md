---
type: Added
title: The development graph along the bottom of the screen
---

`engine/hud/bottom_graph.hpp` draws samples as columns across the bottom of a game's 2D screen,
newest at the right, scaled and held to a height. Quake II's `scr_timegraph`, `scr_debuggraph`,
`scr_debuggraph_height`, `scr_debuggraph_scale` and `scr_debuggraph_shift` draw each frame's time with it.

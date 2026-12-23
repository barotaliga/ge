---
title: When the reading gets better, the steps after it do harm: tune them again with each new weights file
date: 2026-12-23
scope: engine/blueprint/draw.cpp, engine/blueprint/flow.hpp, engine/blueprint/material.cpp
concepts: [redraw, lines, crispen, banding, wavy, pipes, in-game, seams]
---

Line redrawing set for a soft reading (three passes) made pipes wavy and drew bands on round shading once
the reading was good. What fixed it, each seen in the first map of the game and not on a sheet of single
textures: two passes; a straight line followed far and a bent one a little (a pipe straight, a ring round);
only a real edge pulled together (twice the least slope), so a pipe's shading stays round; and what stands
out of its line on both sides (a clamp, a brick's joint) left alone. Look at wood and brick after any
change to the smoothing: it is the small marks across a grain that go first. Shift the source by half its
size, grow it and compare: that is the test for seams, as a border looks fine until it is in the middle.

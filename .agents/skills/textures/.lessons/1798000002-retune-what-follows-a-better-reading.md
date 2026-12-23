---
title: When the reading gets better, the steps after it do harm: tune them again with each new weights file
date: 2026-12-23
scope: engine/blueprint/draw.cpp, engine/blueprint/flow.hpp, engine/blueprint/material.cpp
concepts: [redraw, lines, crispen, banding, wavy, pipes, in-game, seams]
---

Line redrawing set for a soft reading (three passes) made pipes wavy and drew bands on round shading once
the reading was good. The fix was less of it: two passes, no pull below a clear step in lightness, and
the drawing kept whole on metal and glass. A close-up of single textures hid this; the same wall in
the first map of the game showed it at once, so look in the game before believing a sheet. Shift the
source by half its size, grow it and compare: that is the test for seams, as a border looks fine
until it is moved to the middle.

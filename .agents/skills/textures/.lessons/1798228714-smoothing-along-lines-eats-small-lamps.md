---
title: Smoothing along lines eats small lamps, so undo it where it moves a texel's mean colour, and leave slanted lines more room
date: 2026-12-25
scope: engine/blueprint/flow.cpp, engine/blueprint/draw.cpp, engine/blueprint/material.cpp
concepts: [redraw, lines, lamps, electronics, colour, grain, rust, blueprint]
---

Machinery went wrong after the reading, not in it. Score each stage apart (the reading, the lines,
the end) against surfaces the painter invents, since only there is the truth known: metal's colour
missed by 34 after the reading and by 47 at the end (thousandths of OKLab), and that gap says where
to look before any training.
Four causes, each with its own cure: a lamp shorter than the smoothing's reach is drawn out along its row
(put back what moved a texel's mean); one tight limit for that made diagonals wavy, as a slanted
line's texels do change when it is straightened (allow them five times as much); red was taken for
rust and given grain (rust is never that pure); a flake beside a lamp took the lamp's miss, which is
its opposite hue (clamp marks to the hues of the 3 x 3 source texels).
Test it with lamps two texels wide in a row, not one long strip: the strip passed on the old code.

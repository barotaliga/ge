---
title: A body under Quake's or Quake II's collision set needs a way out of a solid, before and after its move
date: 2026-12-24
scope: genres/shooter/leave_solid.cpp, games/shooters_edge/q3/defs/q3_move_carry.cpp
concepts: [collision-set, stuck, frozen, start-solid, trace-rules, nudge]
---

Those games' trace drops a hit whose entering fraction is below -1, so a box 1/32 off a wall that
drifts slowly into it ends up to 1/32 inside with fraction 1, and the next trace starts in solid: the
slide zeroes the velocity and he never moves again. Between a curve's facets the next slip goes a unit
deep. Their own bodies step out (Quake's nudge) or go back (Quake II's snap); a body that borrows the
set must too: `leave_solid` before the move and after it, and the move taken back when neither place is
free. A straight hall does not show it; `se-q3-walls` on real maps with patches does (q3dm13).

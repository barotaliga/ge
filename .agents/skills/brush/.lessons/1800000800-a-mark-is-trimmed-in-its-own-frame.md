---
title: Trim a mark in the square's own frame, and list a fixture's patch in a leaf before asking for it
date: 2026-12-03
scope: genres/brush/mark_cut.cpp
concepts: [mark-cut, cut-mark, mark-square, trim, frame, leaf-marks, fixture, patch, picture-coordinates]
---

`cut_mark` cuts a square mark out of the map's surfaces (`genres/brush/mark_cut.hpp`). Three things
that were not obvious while it was written:

- **Turn each triangle into the square's frame first** (across, down, depth from the square's
  middle), then trim against six bounds that are plain numbers on one axis each. The picture's
  coordinates of every corner fall out of the same numbers (`0.5 + across / (2 * half)`), so there
  is no second projection to keep in step with the trim, and a corner made on a bound is set to the
  bound exactly, so a piece's edge has `s` or `t` of exactly 0 or 1.
- **A corner exactly on a bound is kept as it is and makes no crossing.** Asking only "are the two
  ends on different sides" gives a second corner at the same place when one end sits on the bound;
  the piece then has a zero-length edge and a fan with an empty triangle. A crossing corner is made
  only when both ends are strictly on opposite sides.
- **The fixture's version 46 writer lists its vault in no leaf.** A compiled map lists a patch in
  every leaf it passes through, and the cutter finds its surfaces through the leaves' lists, so a
  test that wants a mark on the fixture's vault appends the vault's surface to the list of the leaf
  that holds the place (`tests/brush_mark_cut_test.cpp`, `a_curved_vault_takes_a_mark`). Changing
  the writer instead would move every digest that draws the fixture.

**While a long check holds the build tree:** a changed source and its test can still be proved in a
worktree by compiling them alone with the main tree's flags (from `compile_commands.json`) and
linking them ahead of the main build's libraries, so the worktree's objects win over the library's
older ones. It is a way to keep working, never a gate: the same test runs in the tree before the
push.

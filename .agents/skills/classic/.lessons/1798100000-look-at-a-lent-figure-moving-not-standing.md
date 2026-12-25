---
title: Look at a borrowed figure MOVING, in the played game's window, before calling it drawn
date: 2026-12-24
scope: games/shooters_edge/classic/held_parts.cpp
concepts: [cr-monsters, cr-player, lent-monsters, figure-bones, join-parts, frame-group, se-q2-deaths, remix]
---

A still of a figure hides most of what goes wrong with it. A model joined from parts had every
frame in group 0, so the window drew its first pose for ever: the stills looked right, and so did
every test of the frames. Film one that runs, fires and dies (`se-q2-deaths --remix=<folder>
--kinds=ai_soldier --alive=1`, 1.5 minutes) and compare two moments.

- `Frame::group` is the number a window asks for: each frame its own, unless frames loop by time.
- A campaign's skin files name models that shipped under another ending (`.md3` for `.mdc`), hats by
  a skin file with no ending, and some name no head at all (the folder's own is meant).
- Draw from `RemixFiles::files`, not the played game's own: the lent figure is in the other packs,
  and a missing one is simply not drawn.
- Lend sample rows BEFORE the campaign program is made: it takes them in as it is created.
- `r_quality` sets `r_living` too: write `--cvars="r_quality 2; r_living 0"` in that order.

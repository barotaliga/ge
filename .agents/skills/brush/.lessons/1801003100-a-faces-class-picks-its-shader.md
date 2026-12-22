---
title: A light's code costs every pixel of the shader that holds it; sort the faces on the cull, not in the shader
date: 2026-12-22
scope: kits/brush/app/bsp_cull.wgsl, kits/brush/app/bsp.wgsl, kits/brush/app/face_reach.cpp
concepts: [face-class, untaken-code, registers, figures-shadows, tiles, knockout, se-timedemo, spans]
---

The modern faces' shader held the moment's lights and the real-time sky for every face; parting the
solid faces in three runs by what can reach them took 0.4 to 1.1 ms off 2560x1440 (docs/perf.md).
A new term in the modern look goes in the class that needs it, never in `fs_modern_plain`.

- The figures' shadows did NOT gain from being narrowed: a draw a face, a draw a light, a cone's
  volume and an 8 x 8 tile pick by compute were each slower than the one screen triangle. One of
  them read 1 ms faster only because its triangle was wound backwards and culled: check the
  picture before believing a time. What did gain: the CPU marks a grid of cells and the ways round
  each light (`figure_cells.hpp`), so a pixel's first read says no.
- `se-client --spans=100` at fixed views is steady to about 1%; `se-timedemo`'s median moves by 5%.
  Judge a step by the first, report both.
- Average fps comes from `se-timedemo --stride=1` alone: with a stride the GPU catches up in the
  frames that are not timed, and the figure reads up to twice too high.
- Base and change run in turn, three times each: one run's median moves by 0.4 ms.
- Which term costs is found by taking its code out of a scratch build, not by its cvar.
- `se-client --game=<dir> --map=<m> --views=<getpos> --spans=200` times one spot a player reports.
- A kind only some faces are (the sky, a teleporter, a liquid) costs the walls too: the solid faces'
  own sets (`#set solid*`) took 0.3 to 0.6 ms off. A new kind's code in `modern_face` goes inside
  `#if !solid`, a finish's inside `#if !dull`, a fog's inside `#if !clear`.
- To price terms by the dozen, put a scratch `override` bit mask in the shader set from an
  environment variable: one build, one run a bit. Past the first few terms the saving stops adding.
- A pass costs on both sides of the bus (its driver work in the submit, its load and store on the
  GPU) whatever it draws: a moving light's six cube sides as six viewports of one pass won 3 to
  5 %, drawing 95 % fewer triangles in six passes 1 %. Count a step's passes before its triangles.
- `se-timedemo` pictures differ between two runs of one build (the clock is the wall's): hold a
  change by `se-client` and `se-q3-world` stills.
- A branch no pixel takes costs about 0.02 ms; the relief's march, when taken, 0.45. Cut what a
  taken loop does a step (its place in the atlas worked out once, one filtered read) before its steps:
  half the steps saved 0.1 ms and showed.
- Before leaving a pass out "when nothing needs it", count the demos' frames that need it: a smooth
  floor or wet blood is on screen in 89 to 100 % of them, so `mirror.keep` cannot be skipped.
- Occlusion culling is not free: where a map has a visible set and its depth is drawn before it is
  shaded, a pyramid with its second cull and draws cost 0.37 ms and saved 0.05 to 0.09, on a 29 MB
  map too.

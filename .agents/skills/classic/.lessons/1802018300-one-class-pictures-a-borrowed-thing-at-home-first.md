---
title: Picture a borrowed thing at home and borrowed, at quality 0 and at 9, before trusting its code
date: 2026-12-25
scope: games/shooters_edge/rtcw/client/gpu_rtcw_worn_things.cpp, games/shooters_edge/rtcw/client/gpu_rtcw_things.cpp, games/shooters_edge/rtcw/client/rtcw_game_screen.cpp
concepts: [cr-items, cr-crosshair, borrowed-look, muzzle-flash, model-look, shadow-caster, default-mark]
---

What looked right in the code and was wrong in the picture:

- A changed copy of a model that is played on the GPU (one with its flash taken off) needs its own
  `g3::model_look`; with the first one's it draws the unchanged model.
- A thing drawn by a path of its own throws no shadow until it is pushed to that game's list of
  casters too.
- `CrosshairMarks` gives the lending game's DEFAULT mark first. The played game's default number is
  not 1 everywhere (Wolfenstein's and Quake III Arena's is 4): map default to default.
- `cr_crosshair` is saved in the config of the test's home folder: name it on every start.
- Two games' packs loaded, one change of `r_quality` a window: more runs a container out of memory.

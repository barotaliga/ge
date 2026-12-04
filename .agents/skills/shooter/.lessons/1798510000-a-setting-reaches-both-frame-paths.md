---
title: A view, hand or HUD setting must reach both of the window's frame paths
date: 2026-12-04
scope: games/shooters_edge/client/main.cpp, games/shooters_edge/client/present.cpp, games/shooters_edge/client/demo_eyes.cpp, games/shooters_edge/client/held.cpp
concepts: [frame-paths, listen, watched, demo-eyes, view-state, one-setting-every-mode]
---

The window draws a map played here (the listen path: `frame_view`, `step_held`, `hand_fx`,
`draw_listen_bar`) and a watched stream (a server joined, a demo, TV: `demo_eyes_view`,
`step_demo_held`, `draw_recorded_bar`) by two separate paths in `client/main.cpp`. A setting wired
into one silently does nothing in the other, which the owner treats as a bug ("one setting, every
mode", docs/porting-games.md). Carry the view's values in `ViewState` (filled by
`apply_view_cvars` each frame) and hand the watched path `DemoEyes::view`; put drawing both share
in one function (`draw_status_2d`, `after_world_frame`, `hand_fx`); and when two modes each have a
switch for one subject, keep one and make the others its synonyms (`r_lerpmove` with `cl_lerp`,
`demo_lerp`). TV skips `playback_step`: what a played demo does each frame for the watched player
goes in `live_step` too. main.cpp sits at the 2000-line cap, so a fix there moves shared code out
rather than adding lines.

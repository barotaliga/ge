---
title: A staged effects scene needs the pack's palette, and its models in the draw's list
date: 2026-12-13
scope: games/shooters_edge/labs/gpu_se_blood_lab.cpp, games/shooters_edge/client/effects/world_fx_flights.cpp
concepts: [lab, palette, read-fx-palette, blood-trail, gib, model-list, baseline-mod, staged-scene]
---

A lab that steps `step_fx` on its own `FxState` gets white specks from every palette effect (a
bleeding piece's trail) until it calls `read_fx_palette(files, state.palette)`. And the baseline
mod precaches no gibs: a staged burst adds the piece models to the list it hands
`create_world_draw` instead of looking for them in the server's. New files under
`games/shooters_edge/client/` or `games/q3/client/` are an explicit list in the CMake file (a build-file
change reaches everything); `app/` is globbed.

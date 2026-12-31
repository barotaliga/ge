---
title: A pane whose room is not kept yet mirrors black; a still needs some thirty frames first
date: 2026-12-24
scope: kits/bsp/app/bsp_glass.cpp, games/shooters_edge/client/world/world_draw_glass.cpp, games/shooters_edge/games/q3/labs/gpu_se_q3_world_lab.cpp
concepts: [glass, r-glass, window, kept-room, settle, black-reflection, mirror, stained-window, bullet-hole]
---

A pane's room is drawn a face a frame and fades in by the clock, so a lab that draws two frames at
one time shows glass that mirrors nothing, however strong `reflect` is. Before touching the shader,
draw more frames with the clock running: `se-q3-world --settle=30`, `se-client --settle=40`.
To see a player in it: `se-q3-world --eyes=... --things=1` stages two (their boxes are what turns
the figures' mirror on).
A window painted on a wall shines over what is drawn before it: marks on it are drawn after the
glass, where on a pane one sees through they go before.

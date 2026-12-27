---
title: A device with a browser's limits counts every texture a layout lists; run the game with GE_GPU_LIMITS=default
date: 2026-12-27
scope: kits/brush/app/bsp_draw_probe.cpp, kits/brush/app/bsp_draw_looks.cpp, tests/brush_browser_limits_test.cpp
concepts: [browser, limits, sampled-textures, narrow, bind-group-layout, web-viewer]
---

A pipeline that reads 14 textures still fails when its group lists 18. Before a web build, run
`GE_GPU_LIMITS=default labs se-client --game=<packs> --map=dm3`: the same refusals name themselves
in seconds, and the pictures compare with a run without it (the first view is the same to the bit).
In the page on a software adapter a frame takes tens of seconds: shrink the canvas to 320x180. Its
first frames stand at 0 0 0 (sky under the floor, walls cut off) until a player is there to follow,
which is no fault of the map's drawing: stage `--views=0,0,0,0,0` beside it.

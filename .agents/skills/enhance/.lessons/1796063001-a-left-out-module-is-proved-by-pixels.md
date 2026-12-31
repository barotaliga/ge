---
title: A module left out is proved the same as its off setting by drawing both, in one build
date: 2026-11-30
scope: games/shooters_edge/menu/, games/shooters_edge/app/look.cpp, games/shooters_edge/labs/
concepts: [build-module, quality-zero, pixel-proof, menu, console-only]
---

"Without the module the game looks as QUALITY 0" is held by the `se-world` lab, not by a second
build tree: the left-out build's registration is a function any build can call
(`add_unenhanced_picture_cvars` plus `hold_level_zero`), so the lab sets one console that way and
another at `r_quality 0`, draws both from every view and fails on one pixel's difference. Keep the
OFF branch of `add_picture_cvars` a call to that function, never its own copy, or the proof checks
something the OFF build does not do. The picture's size (`r_scale*`) is a frame-rate step, not a
look: a left-out build keeps the window's size, and the proof sets both sides' size alike.
The module's menu is one row (VIDEO's QUALITY); every other switch is the console's and the
config's. Window recipes reach the enhancing by `enhance` and the console's end line, not a page.

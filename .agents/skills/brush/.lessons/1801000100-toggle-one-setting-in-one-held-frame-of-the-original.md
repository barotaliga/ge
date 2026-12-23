---
title: To compare one effect with the original, hold its world still and toggle the setting between two frames
date: 2026-12-23
scope: games/shooters_edge/labs/gpu_gen3_shadows_lab.cpp, kits/brush/app/cast_shadows.cpp
concepts: [original, compare, cg-shadows, testmodel, agent-pause, cast-shadows, overlap, difference]
---

Scoring whole frames against the original hides a small effect under doors, flares and moving people that one side lacks (a truck's shadow matched to 99.6% in a frame that was 77% within 4 levels). Pause the original, capture with the setting off, switch it, capture again: the pixels that part are the effect alone. Do the same with ours and score the two sets of pixels, both over either.

Its console's `testmodel <file>` stands a model 100 units along the eye's direction, turned by the view's yaw plus 180, so any model of the packs can be staged with no game code; then move the eye with `setpos` to look at it. Name the `.mdc` where the pack holds only that. Take the scripted camera off first (`cameraInterrupt`), and set `r_stencilbits` before the renderer starts.

A test's map made by hand needs a node and a leaf that marks the face, or moving lights find nothing. In WGSL `cast` is a reserved word.

Quake III Arena is staged the same way, as a spectator (`team s`, so no gun or body of your own is in the frame). `set disable_<classname> 1` before the map loads, a line an item class the maps hold, leaves its items out: each casts, and counted as ours missing a shadow (36% where the model's own was 99.8%).

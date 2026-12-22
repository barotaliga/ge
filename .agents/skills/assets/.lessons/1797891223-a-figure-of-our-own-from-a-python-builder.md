---
title: A figure built from distance fields: stamp it by hand, catch weapons in the floor by number
date: 2026-12-21
scope: games/shooters_edge/content/players
concepts: [warden, player-figure, builder, stamp, ge-asset, deaths, atlas, sparkle, ragdoll]
---

`ge asset build <name>` first builds the whole debug preset. While a builder is being worked on, run
its `build.py` with the `bpy` module directly, copy the .glb in, then `build/debug/assets stamp
<name> --blender=<version> --root=.` and `assets check`: a minute, not a build. Keep the solved
frames (`WARDEN_KEEP=<npz>`) and render any of the 143 from them in seconds.

A weapon through the floor in a death frame does not show from the front: test every frame's lowest
vertex by piece (body, gun, axe) instead. A limp body has no ball for what it holds, so the drawn
frame, not the points, must turn the gun out of the floor (`keep_held_out`); a lab that poses the
skin itself shows the fault still there.

A figure's picture is read texel by texel (no mips): 1024 on a man 40 pixels high sparkles. Hand
the renderer the halved copies as skins of their own and pick one by the texels a pixel covers.

What stands in for one model must be cleared for the next one read: `wears_own` left set put the
figure's picture on every backpack. Film a kill, not only a posed row: the pack drops there.

Paint for the game's light, not for a render: open sky lights a figure several times over, so a
picture at a render's brightness bleaches white on dm3. Hold its mean to the game's walls (30 to 55
of 255; `classic_own_figure_test` checks it) and look at it once outdoors.

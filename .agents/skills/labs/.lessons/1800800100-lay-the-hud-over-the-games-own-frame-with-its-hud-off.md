---
title: To hold a HUD against the game's own, draw ours over the game's frame taken with its HUD off
date: 2026-12-03
scope: games/shooters_edge/games/q3/labs/se_q3_hud_lab.cpp, games/shooters_edge/games/q3/hud/q3_hud_feed.hpp
concepts: [hud, backdrop, compare-with-the-game, paused-frame, pixel-difference, string-view-lifetime, scene, measured-shot]
---

A HUD cannot be compared pixel by pixel over a plain field: half of what differs is the blend with
what is under it. Take the game's frame twice at the same paused moment, once with its HUD and
once without, and give the second to the lab as a backdrop (`--backdrop-<scene>`): the two
pictures then differ only where our HUD does. On Quake III Arena's plain bar that left 36 pixels
of 307,200 off by more than a tenth, all filtering at edges. A frame with a power running is not
still even when paused (the weapon's glow moves), so read its difference by region. A shot drawn
with a pack or a backdrop is `measured`: the player's pixels are shown, never hashed. A scene
that holds a snapshot of string views must keep what they point into beside it and must not move:
the lab's first run read a message out of a memory already gone.

---
title: Which surfaces a moving light falls on is state kept between frames, not a function of the frame
date: 2026-12-03
scope: genres/brush/app/material_light.cpp
concepts: [moving-light, light-memory, first-leaf, stale, classic-picture, pixel-match, flicker]
---

The classic picture's moving lights (`material_light.hpp`) fall on the surfaces the map's tree
gives them: each light goes down the tree, and a surface is asked about a leaf's lights by the
FIRST leaf of the view that marks it. Two things follow that no reading of one frame gives:

- A leaf with no light changes nothing on its surfaces, so a surface keeps the lights an
  earlier frame gave it, and they are drawn wherever the blob still reaches. A light that has
  stood a while lights more than one that has just appeared (`LightMemory`).
- A large face first marked by a leaf the light does not reach is never asked again, so a
  light can miss the floor it stands on. q3dm1's first player start shows it: 7% of the frame
  changes under a power-up's light where 40 to 50% does elsewhere.

**The rule:** keep what the surfaces hold in the draw, from frame to frame and from view to view
(a mirror's view is walked after the frame's own and both are drawn by what is left), and give
a test or a lab frame that stands alone a `forget()` and, for a light that flickers, a frame
staged at its widest radius first.

**How it was matched:** the game picks a power-up's radius anew each frame (200 to 231), so the
lab tries all 32 and keeps the nearest (`--light-flicker=32`); the score falls smoothly either
side of the right one (99.998% at the radius, 99.96% two units off), which is itself the check
that the blob's size and fall-off are right. Shoot the original with `r_drawentities 0` for the
map alone: the light still falls, the figure and the items do not get in the way.

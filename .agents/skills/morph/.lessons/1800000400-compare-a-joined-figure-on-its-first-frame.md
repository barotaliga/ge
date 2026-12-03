---
title: Hold a figure of joined parts to its game on a frozen first frame before any clock runs
date: 2026-12-03
scope: genres/morph/tags.cpp
concepts: [tags, joined-parts, figure, third-person, first-frame, q3-look, level-of-detail, skin-file, stale-object]
---

A figure of three models hung on tags has many things that can each move a pixel: the tag mixed
between frames, the parts' turns, the light, the materials, the level of detail, the camera.
Comparing a running figure to its game's frame mixes all of them with the clocks.

1. **Freeze the clocks first.** With the game's animation speed at nothing every part holds its
   first frame, the world paused, the camera behind the figure: what is left is tags, turns,
   light and materials, and each wrong one shows as a shape (a barrel not rolled, a torso tipped
   by the view's pitch when the game's own figure never tips at once).
2. **Read the camera's place from the game's frame, not from your own sum.** The frame's state
   gives the eye it used; drawing from that eye takes the camera's wall traces out of the
   comparison.
3. **Run every figure, not the one you built with.** One figure of 29 scored lower: its skin
   file named a material whose second stage's picture is not in the files. The game draws what
   it read before the fault for a skin file's material, and the stand-in for the same fault on a
   map. A matrix over all the figures found it; the first figure never would have.
4. **A far view checks the level picked, a near one cannot.** Stand the camera at 500 units and
   the coarser model is the one drawn; the pick is a sum on the model's reach and the view's
   scale, cheap to hold by a test.
5. **When objects are built apart from the tree's build, rebuild every object that sees a changed
   record.** An older object with the record's old layout gave its inline destructor to the
   link, and a correct reader failed with a use after free.

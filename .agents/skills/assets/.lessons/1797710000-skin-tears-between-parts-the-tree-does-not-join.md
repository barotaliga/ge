---
title: Skin tears worst between parts the mesh joins and the tree does not; tie them, don't tighten joints
date: 2026-12-19
scope: engine/ragdoll/derive.cpp, engine/ragdoll/body.cpp
concepts: [ragdoll, skin, stretch, tear, ties, derive, joints, ranges, ogre, noise]
---

Before blaming a change for a limp skin's stretch, run many blows (8 directions x 3 strengths): one
death moved the Quake ogre's worst stretch 2.02x to 2.28x by noise alone. Then print the worst edge
and its two parts: on the ogre it was always the same edge, between two parts the mesh joins but the
tree reaches only through two joints (forearm on trunk). Each joint stayed in its range; together
they pulled that skin apart. Narrowing the ranges (widen_deg 15/5/0) changed nothing. What works: a
tie per such pair (the longest edge across, its length range over the frames plus 10%), held each
pass as a rigid two-bone distance constraint over the bones' four points (barycentric shares).
Max 3.41x to 2.67x. Ties on parts the tree already joins gave mixed results: leave those to ranges.

---
title: A limp body that looks stretched or flattened is usually its skin's bind, not its bones; measure the mesh's edges, not the bones
date: 2026-12-09
scope: engine/ragdoll/skin.cpp, engine/ragdoll/shapes.cpp, engine/lab/labs/ragdoll_lab.cpp
concepts: [ragdoll, skin, bind, fit, capsule, stretch, warp]
---

The `ragdoll` lab's bone stretch stayed under 2% while dead soldiers and ogres lay as torn sheets:
the bones were rigid, the vertices were bound to the wrong ones. Binding by the nearest bone axis
gives a chest's flanks to an arm hanging against them (the arm's axis is nearer than the spine's),
and a fit whose joints are drawn toward their nearest points pulls the arm bones into the chest.
Bind and fit by depth in a capsule (distance as a share of the bone's radius), and keep the body's
girth (fins, contacts) measured apart: a short bone buried in the trunk gets almost no points of
its own, and a girth taken from its capsule collapses, which made the body ripple after landing.
First check for a warped corpse: the lab's `skins` sheet and its `skin-%` column (worst mesh edge
stretch), then a game's deaths lab with `--game` close up (`--range=90`). In Quake's deaths, the
box thrown up as a monster dies is its dropped backpack, not a piece of the mesh.

---
title: A function a seam points at stays a plain function in the game, over the kit's template
date: 2026-12-19
scope: kits/gen3/space.hpp, kits/gen3/brush_collide_impl.hpp, games/shooters_edge/q3/server/q3_space.cpp
concepts: [template, function-pointer, collide-seam, explicit-instantiation, entity-space]
---

The entity space's map half is a table of function pointers (`Collide<Trace>`), and the game's
callers fill it with `q3_sweep_box` and `q3_box_contents` by name. When the box clip became a kit
template (`sweep_box<G>`), the game kept those two as plain functions in its one instantiating
file that forward to the template: inline wrappers would do for calls, but a seam that takes the
address in another file needs one definition to point at. The kit's own code points at the
template directly (`sweep_box<G>` in `brush_collide<G>`). The space's game struct reads the
rules' entity only through its link record (`r`) and its wire state's number, model and solid,
so the survey's "slim link record" cut needed no new record: the template names the fields it
reads, and the next game's entity only has to carry them. The kit links the shooter genre for
`Vec3f` and the turned-model maths (`PLUGINS brush shooter`).

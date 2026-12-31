---
title: A pipeline made the first frame a switch is on is waited for before that frame draws
date: 2026-12-17
scope: games/shooters_edge/client/world/world_debug_views.cpp, engine/gpu/pipeline.hpp
concepts: [pipeline-set, add-render, finish, debug-view, lazy-pipeline]
---

`PipelineSet::add_render` only starts compiling: the entry's `render(i)` is a null pipeline until
the set is finished, and `SetPipeline` on it crashes in Dawn's validation (a SEGV in
`ObjectBase::GetDevice`). A load's pipelines are finished with the load; one made later, the
first frame a debug switch such as `r_showtris` turns on, calls `pipelines.finish(device)` right
after it is added (one wait, once), or it is drawn from the next frame on.

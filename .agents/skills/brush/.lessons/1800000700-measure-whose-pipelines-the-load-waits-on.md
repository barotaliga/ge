---
title: Before claiming a faster load from fewer pipelines, count whose pipelines the load waits on
date: 2026-12-03
scope: genres/brush/app/bsp_draw.cpp
concepts: [load-time, pipelines, world-look, looks-for, shader-cut, software-adapter, measurement, load-step]
---

The world's pipelines became three sets, one a look, and a load makes the set in force
(`create_bsp(..., looks)`, `looks_for`). The expected win was a shorter load. On the container's
software GPU there was none to claim: the `gpu-bsp` lab's load makes 53 pipelines with every set
and 50 with the OpenGL look's alone, and waits about 10 s either way, because 48 of them are the
frame's own (the sky, the post chain, the water) and the wait is theirs.

**The rule:** print the count beside the time (`load.pipelines` beside `load.pipelines.ms`) before
writing a number into the ledger, and run the sets alternately, several times each: a 3% difference
under a 10% spread is not a result. Say what the change does hold (fewer pipelines made, a module
that carries one look's code, the exit's "builds only the sets it can show") and leave the time to
the machine whose compiler the cut was for.

**What makes the cut safe:**

- A look that changes inside a map is a load step (`add_world_looks` between `gpu::begin_load` and
  `gpu::end_load`), asked for from the same options the frame is staged with (`looks_for`), right
  before the frame is prepared. Asking from anything else (the settings at load, say) lets the two
  disagree for a frame.
- A frame staged for a set that was not made draws no world and says so once
  (`world_look_made`): a pipeline slot left empty must be a checked state, never an index used.
- A pipeline's label is its key (`PipelineSet::find`), so a set added twice is made once.

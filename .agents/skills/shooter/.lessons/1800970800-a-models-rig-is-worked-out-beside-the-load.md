---
title: Anything worked out per model that costs over a few milliseconds runs beside the map's load, and a lab that films it waits for it
date: 2026-12-18
scope: games/shooters_edge/client/ragdoll_rigs.cpp, games/shooters_edge/client/world_models_read.cpp, games/shooters_edge/labs
concepts: [map-load, ragdoll-rig, derive_rig, std-async, model-memo, lab-determinism]
---

`derive_rig` costs 70-150 ms a Quake figure at -O2 (e1m2's five figures 0.56 s), against a map
load the classic perf bar holds to the original's. So it is started on its own thread when the
model is read (`ragdoll_rig_later`: the frames copied first, since the spare frames are appended to
the morph model right after), kept in `ModelMemo` across maps, and a death uses it only once ready
(`rig_now`). A lab that films a death right after building the world waits for every started rig
(`labs/limp_skin.hpp`'s `wait_for_rigs`), or its numbers depend on the thread's timing. To measure
such a cost without a release build, dump the inputs from the debug lab and time the engine's
function in a one-file `g++ -O2` program with the module's sources.

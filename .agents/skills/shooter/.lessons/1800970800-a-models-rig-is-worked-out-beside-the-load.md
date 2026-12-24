---
title: Anything worked out per model that costs over a few milliseconds runs beside the map's load, and a lab that films it waits for it
date: 2026-12-18
scope: games/shooters_edge/client/fallen_makeup.cpp, games/shooters_edge/client/world_models_read.cpp, games/shooters_edge/labs
concepts: [map-load, ragdoll-makeup, make-up, std-async, model-memo, lab-determinism]
---

A figure's bones and hide (`make_up`) cost up to a tenth of a second at -O2, against a map
load the classic perf bar holds to the original's. So it is started on its own thread when the
model is read (`makeup_later`: the frames copied first), kept in `ModelMemo` across maps, and a death uses it only once ready
(`makeup_now`). A lab that films a death right after building the world waits for every one started
(`labs/fallen_notes.hpp`'s `makeup_notes`), or its numbers depend on the thread's timing. To measure
such a cost without a release build, dump the inputs from the debug lab and time the engine's
function in a one-file `g++ -O2` program with the module's sources.

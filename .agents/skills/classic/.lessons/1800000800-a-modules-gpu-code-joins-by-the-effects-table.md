---
title: A game module's drawing code joins the window by the effects table, never the client's
date: 2026-12-03
scope: games/shooters_edge/client/world_things.hpp
concepts: [client-module, fx-module, world-things, make-things, no-gpu-client, module-table, classic-picture, materials-at-read]
---

Quake III's figures, items and shots in the classic picture needed a drawer only the q3 module
can write, and it includes the GPU's headers. The first cut hung it on `ClientModule`, which the
no-GPU client library builds: it would have pulled the GPU into the headless client.

**The rule:** a module's code that touches the GPU goes in a file of its own
(`<id>/client/<id>_world_fx.cpp` and what it calls), listed in `se_client_gpu_sources`, left out of
the no-GPU client by the exclude pattern in `games/shooters_edge/CMakeLists.txt`, and reached
through the module's row of `FxModule` (`client/world_fx.hpp`). Shared client code finds the row by
the loaded game's adapter (`client_modules()` then `fx_of(m->id)`), and keeps only forward
declarations of a module's types (`Q3Scene` in `world_fx.hpp`), never its headers.

**What the seam has to carry:**

- Every material a thing is drawn with joins the map's scene at the read (a material draw takes
  none later), so the read is told what the match shows (`ModelLoad::figures`), and a thing that
  turns up later is drawn with one that was read and says so (`WorldThings::stood_in`).
- The draw is made with room for the most a frame can hold (`WorldThings::room`), and a frame is
  held to it: what does not fit is left out, never grown into.
- A frame's scene pointer lives as long as the frame: read it while the frame is drawn, keep
  nothing of it but what is keyed by an entity's number (a figure's memory, a barrel's spin).
- What is remembered by an entity's number is stood anew when the entity was not in the frame
  before: a fresh animation clock blends from frame 0, which in a figure's files is the first
  frame of a death, for one frame. A lab that stages figures in several views of one world gives
  each view its own entity numbers, or the second view's figures trail round from the first's.

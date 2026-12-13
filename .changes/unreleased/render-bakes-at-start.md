---
type: Changed
title: The renderer's CPU tables can be baked on a thread while the window opens
---

`ge::render::start_bakes()` begins the renderer's tables that are made once on the CPU (the clouds' noise volumes and the decals' atlas) on a thread of their own, so a game that calls it as it starts finds them made when its first map loads, about 0.3 s sooner. The tables are byte for byte the same whether it was called or not.

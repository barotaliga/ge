---
title: All the weapons held vanish when the set's frames outgrow one GPU buffer
date: 2026-12-22
scope: games/shooters_edge/view/weapons.hpp, engine/render/viewmodel.cpp
concepts: [held-set, storage-buffer, vertices, clips, clip-rate, vanish, budget]
---

Every baked frame of every clip holds every vertex (32 bytes), and the whole set is one storage
buffer that a device need not bind past 128 MiB. Doubling the triangles of eight weapons went past
it: nothing was drawn in the hand, and the only sign was a `gpu: validation error` in the lab's log.
Count vertices x frames for the SET before a richer round; the clips' rates (`kClipFps`,
`kReloadFps`) are the cheap lever, since frames are blended. `the_sets_frames_fit_one_storage_buffer`
holds it now.

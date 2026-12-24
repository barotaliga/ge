---
title: All the weapons held vanish when the set's frames outgrow one GPU buffer
date: 2026-12-22
scope: games/shooters_edge/view/weapons.hpp, engine/render/viewmodel.cpp
concepts: [held-set, storage-buffer, vertices, clips, clip-rate, vanish, budget]
---

Every baked frame of every clip holds every vertex (32 bytes), and the whole set is one storage
buffer that a device need not bind past 128 MiB. Doubling the triangles of eight weapons went past
it: nothing was drawn in the hand, and the only sign was a `gpu: validation error` in the lab's log.
Count vertices x frames for the SET before a richer round: Quake II holds eleven at once. A fixed
rate wastes poses on the slow end of a shot, so `view/held_run.hpp` keeps the poses the blend misses
by most, each with its own time; how many (`kFirePoses`, `kReloadPoses`) is the cheap lever.
`shooters_edge_own_held_test` and `the_sets_frames_fit_one_storage_buffer` hold it now.

A mission pack adds three or four guns to a game's own (Quake II's Ground Zero: 180 MiB). `fit_poses` leaves out the
poses least missed over the whole set until it fits, so a new gun needs no budget of its own; it does take poses
from the others, so a long `reload` full of turns is paid for by all.

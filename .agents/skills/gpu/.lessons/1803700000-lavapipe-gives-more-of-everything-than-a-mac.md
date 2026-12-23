---
title: Lavapipe gives more storage buffers a stage than a Mac, so every device is held to ten
date: 2026-12-23
scope: engine/gpu/device.cpp, engine/render/frame.hpp
concepts: [storage-buffers, limits, metal, lavapipe, bind-group-layout, visibility]
---

A bind group layout seen by the vertex and the fragment stage counts every buffer in both, read or not.
Group 0's, a pass's and the living light's came to 11 in the fragment stage: made on lavapipe, refused by Metal
(10), and no map's world was drawn on a Mac until main's macOS run said so. `create_device` now asks for no more
than `kStorageBuffersAStage`, so the container refuses it too. The way out is not fewer buffers but honest
visibility: `Slot::storage_verts` for what only the vertex stage reads, `Slot::storage_shade` for what it does not.

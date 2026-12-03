---
title: A rerun of a stage must remove the files it no longer makes, or the reader keeps them
date: 2026-12-03
scope: games/shooters_edge/classicenhance/pipeline.cpp, games/shooters_edge/classicenhance/models.cpp
concepts: [cache, stage, rerun, emissive, glow, stale, version]
---

Quake II's glow range was taken out and the textures stage's key moved, so caches reran; but a
texture that no longer glowed kept its old `emissive.png`, and the game drew it. Each texture's
and skin's optional maps are now removed when a run does not write them, and the stage versions
moved so every cache reruns once. Any new optional file a stage writes needs the same removal.

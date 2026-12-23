---
title: A stage taken out leaves its folder, its record and its downloads in every player's cache
date: 2026-12-23
scope: games/shooters_edge/classicenhance/pipeline.cpp, games/shooters_edge/classic/enhance/cache.hpp
concepts: [cache, stage, removed, drop-unread, drop-record, weights, stale, disk]
---

Taking an upscaler out of the code took nothing out of the caches it had filled: a second set of
walls (gigabytes), its line in `stages.txt`, and 140 MB of fetched weights stayed on the player's
disk for good, and `status` went on listing the stage. The run that replaces it removes them by their
exact names (`drop_unread`, `drop_record`), never by "whatever is unknown", since a newer build may
share the cache. A test seeds the old folder and record and checks both go.

---
title: A few pictures enhanced from a small pack serve the full packs' labs through a linked folder
date: 2026-12-23
scope: games/shooters_edge/labs/gpu_se_client_game.cpp, games/shooters_edge/classic/enhance/cache.hpp
concepts: [cache, set_key, mini-pack, lab, remix, se-client, se-q3-world, before-after]
---

To see one thing enhanced without enhancing a whole game: write a pack of only the files it needs,
run `classicenhance run <folder> --only=textures,models`, and link its folder in a second cache root
under the full packs' key (the first 16 digits of `set_key` over every pack's SHA-256, in load
order; `verify` prints them). A `textures` line must stand in `stages.txt` or `find_cache` finds
nothing. For a remix lay the packs out as `id1`, `baseq2` and `baseq3` beside each other, since the
cache of a file is found by its folder's name. "Before" is the same run at `r_models_upscale 0`.

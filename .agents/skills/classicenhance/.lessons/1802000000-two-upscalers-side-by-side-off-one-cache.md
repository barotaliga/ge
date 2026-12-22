---
title: Two upscalers side by side on a real map come off one cache, by the setting alone
date: 2026-12-22
scope: games/shooters_edge/classicenhance/redrawn.cpp, games/shooters_edge/classic/enhance/upscalers.hpp
concepts: [r_upscaler, blueprint, before-after, se-client, se-q3-world, find_cache, limit, side-by-side]
---

Both sets of walls live in one cache (`textures/`, `textures-blueprint/`), so a before-and-after is
the same lab run twice with `--cvars="r_upscaler 1"` and `"r_upscaler 2"`, nothing copied or swapped:
`se-client --game=<folder with pak0.pak> --map= --views=` for Quake and Quake II, `se-q3-world
--basedir=<install> --map= --look=modern --views=<starts>` for Quake III (its maps hold more entities
than `se-client` takes).

`find_cache` reads a cache only once its `textures` or `pictures` stage is recorded, so to look at the
redrawn walls alone run `--only=redrawn --upscaler=blueprint` and then `--only=textures
--upscaler=kernel --limit=1`: a second, not the trained network's minutes a texture on a CPU. For the
network's side of a full-colour map, a pack cut down to the textures in view finishes in a tenth of
the time; its folders copied into the install's own cache are read the same.

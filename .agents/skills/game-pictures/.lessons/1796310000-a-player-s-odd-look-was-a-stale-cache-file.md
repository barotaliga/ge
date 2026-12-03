---
title: A wall that glowed only for the player was an old file in their cache, not the code
date: 2026-12-03
scope: games/shooters_edge/classicenhance/pipeline.cpp, games/shooters_edge/classic/enhance/cached.cpp
concepts: [classicenhance, cache, emissive, stale, quake2, fullbright]
---

Base2's computer wall glowed in specks on the player's machine. The code made no glow for
Quake II, but the player's cache held `emissive.png` files older than their own `albedo.png`:
a rerun had overwritten the colours and left the old glow, and the reader draws any glow it
finds. Before reading shaders, compare a file's age with its neighbours' and run the stage into
an empty cache (`classicenhance run <pack> --cache=<empty> --only=pack,textures
--upscaler=kernel`, seconds): what the code makes now against what the player has.

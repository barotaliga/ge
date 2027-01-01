---
title: Anything drawn or played from our enhanced cache must first ask whether the player replaced the original
date: 2027-01-01
scope: games/shooters_edge/classic/content/files.hpp, games/shooters_edge/classic/enhance/cached.cpp, games/shooters_edge/client/demos/demo_sound.cpp, games/shooters_edge/client/world/world_models_read.cpp
concepts: [classic-enhance, cache, replace-sound, replace-model, own-effect]
---

The cache is keyed by the game's numbered packs and holds copies by name, so a player's `sound/x.wav`, `.mdl`, `.pcx`,
`.lmp` or map was found by the search path and then hidden by the upscaled copy of the original; a torch, a flare and
a bubble by the engine's own effect. Before reading a copy or swapping in an effect, ask
`content::stands_for_game_file(files, name)`: true when the file that wins is not in a numbered pack, one of them holds
that name, and the bytes differ. `GameCaches::of_file` asks it for pictures already.

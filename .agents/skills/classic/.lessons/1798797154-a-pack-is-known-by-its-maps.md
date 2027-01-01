---
title: Tell a pack by the maps inside it, and let only packs the game needs block it
date: 2027-01-01
scope: games/shooters_edge/classic/content/find_games.hpp, games/shooters_edge/classic/content/known_packs.hpp
concepts: [content, packs, install, import]
---

`find_games` sorts packs by `parts_of` (60% of a part's maps), not by folder or file name: real disks hold
PAK0.PAK in any case, packs renamed, and demos whose folder is named like the full game. Later updates
differ from a part only by size and SHA-256, so an unknown release must pass when all its files read.
When judging a whole game, ask `FoundGame::needs(file)` first: a damaged update or extra pack is left out with
a note, and treating it like the game's own pack refused a full game that plays.

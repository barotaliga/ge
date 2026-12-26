---
type: Added
title: The engine finds demos by map, player, team, score and date
---

`replay/library.hpp` reads every recording in the folders a player names, beside the game, and remembers them. A game hands it a reader of its own recordings; `replay/library_search.hpp` searches them, and `demo_folders`, `demo_folder_add` and `demo_find dm3 player:anna 2004` do so from the console.

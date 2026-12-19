---
type: Changed
title: cfg_reset_game keeps your games; old configs load without errors
---

`cfg_reset_game` now puts the loaded game's settings and keys back to their defaults and deletes its own config, but keeps the games you added on SELECT GAME, their folders and the game you play, so a restart comes back to the same game. `cfg_reset` resets everything, the games you added too, so the next start is like the first. A config saved before a setting was taken away loads without an error: the lines of settings no game has any more, a game's own value of one too, are left out quietly and gone from the next save. nQuake's startup message and bot help name the commands the game has.

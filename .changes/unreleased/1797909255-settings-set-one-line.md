---
type: Fixed
title: Changing a setting from the command line keeps the rest of the config
---

`settings set` and `settings reset` wrote the player's whole config again from what the command line knew, which lost the default keys, the `cr_` settings and values other games had. They now change the one line and leave the rest of the file as it was. They also know a game's own names for its settings and the game's own config, `settings check` reads every config of the player's and accepts the defaults, and a value a setting does not take (`in_enable maybe`) is refused.

---
type: Fixed
title: A mod's or a config file's cfg_reset no longer deletes your settings
---

`cfg_reset` and `cfg_reset_game` delete or rewrite your configs only when you ask: typed, on a key, in a menu or on the command line. A mod's `autoexec.cfg` that held one emptied every game's settings at the start; there it is now left out, and in a config you run with `exec` it puts the settings and keys back and deletes nothing.

---
type: Security
title: exec and cfg_save refuse a file name that leads out of the game's folders
---

A config, a server or a player can no longer read or write a file outside the game's folders through the console: a name with a leading `/`, a drive or a `..` part is refused, and `exec` and `cfg_save` say why.

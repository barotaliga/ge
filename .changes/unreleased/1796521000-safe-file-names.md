---
type: Security
title: exec and cfg_save refuse a file name that leads out of the game's folders
---

A config file or a server can no longer make the console read or write a file outside the game's folders: a name with a leading `/`, a drive or a `..` part in their `exec` or `cfg_save` is refused, and the console says why. Lines typed at the console and the program's command line may still name any file.

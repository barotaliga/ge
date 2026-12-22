---
type: Fixed
title: files named over rcon stay inside the game's folders
---

`cfg_save`, `exec` and `writemanual` sent through the remote console could name a file anywhere on the server's machine. They now refuse a path that leads out of the game's folders, and `writemanual` in a config does too. What you type at the server's own console may still name any file.

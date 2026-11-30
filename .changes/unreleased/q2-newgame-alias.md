---
type: Fixed
title: Loading Quake II from the menu no longer prints an error about its newgame alias
---

Loading Quake II from SELECT GAME after another game printed "'newgame' is a command and cannot be an alias" from its pack's default.cfg. That line is now passed over: the window reads the alias for the first map itself, and NEW GAME stays its own command.

---
type: Added
title: Lines for one game in any config file
---

`scope qw { ... }` in a config holds lines that are QuakeWorld's only, and `scope q2` alone does the same to the next `scope` or the end of the file. A setting in a scope is that game's own value; a bind, an alias or a command there runs only in that game. Older configs read as before. `servers/scaling.cfg` is written this way, and can serve a game twice: `qw_duel` is QuakeWorld with `servers/duel.cfg`.

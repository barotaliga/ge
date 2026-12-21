---
type: Fixed
title: Four engine bugs from the bug hunts
---

A game's player CLI refuses a word for a number (`settings set sensitivity abc`, `server set sv_maxclients many`) instead of storing the range's floor. A dedicated server's end line counts the whole run's wall time after `--realtime` (it read 0.00 s). Console help and the manual keep a game's camelCase related names whole (`cg_tracerLength`, not `cg_tracer, ength`). A captain or coach command naming a slot by a number past any slot (`pick 99999999999`) names nobody instead of stopping the whole server.

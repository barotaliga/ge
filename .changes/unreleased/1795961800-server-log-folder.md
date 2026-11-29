---
type: Added
title: The server log has a folder and a size cap, and sv_logfile is now sv_log_file
---

A dedicated server's log goes to `sv_log_dir` in the game's folder, and past `sv_log_maxsize`
bytes it goes on in a new numbered file. `sv_logfile` is renamed `sv_log_file` so the log's
settings share one name; QuakeWorld's `sv_logdir` and `sv_maxlogsize` set ours.

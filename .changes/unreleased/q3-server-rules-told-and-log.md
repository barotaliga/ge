---
type: Added
title: Quake III Arena servers tell rule changes, keep the match log and count a restart down
---

A Quake III Arena server now tells everyone when a rule changes during a match, such as the frag limit or gravity. The dedicated server writes the match log to games.log in the base folder (g_log names another file, g_logsync writes each line at once). Clients are told the server's fixed movement step, so prediction matches it. A restart typed on the console counts five seconds down for everyone first, or the seconds given.

---
type: Added
title: Quake III Arena matches record themselves, on servers and hosted here
---

Our Quake III Arena server now says its match's phase in its server info (`status`: Standby, Countdown, In progress, End, as QuakeWorld's servers do; a stock client ignores it), and a Quake III match you host reports it too, so `match_auto_record`, `match_auto_logconsole`, `match_auto_sshot`, `match_save` and `match_forcestart` work for Quake III as for the other games. The match is kept as `<name>_NNN.dm_68` on a server, `<name>_NNN.geds` when hosted here.

---
type: Added
title: Matches on our Quake II servers record themselves
---

Our Quake II server now tells our client when its match starts and ends (a new extension the client asks for; a stock client is sent nothing new), so `match_auto_record`, `match_auto_logconsole`, `match_auto_sshot`, `match_save` and `match_forcestart` work on our Quake II servers as on QuakeWorld's. The match is kept as `<name>_NNN.dm2`. A stock Quake II server says nothing about its matches, so there they still record only by hand.

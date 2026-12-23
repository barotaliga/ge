---
type: Added
title: Join ping limits, a download rate and a game's own server filters
---

A game on the engine can now give its server `sv_join_minping` and `sv_join_maxping` (a newcomer too near or too far is refused, with their ping told) and `sv_download_maxrate` (the rate a player gets while a file downloads). All are off unless set. A game can also add filters of its own to the server browser, on any word its servers answer with. The classic games take these up later.

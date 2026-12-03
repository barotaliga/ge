---
type: Added
title: A Quake III Arena server records every match with every player in it
---

The dedicated server on the Quake III Arena module writes each match as one replay file (`--record`, `sv_autorecord`): every player's state, every entity and the lines told, from the match's first frame to its scores, closed with the match's report. Played back, any player's view is the one the live server gave (the `se-q3-record` lab). A player whose machine takes long to make a level is no longer put out by the link after five seconds.

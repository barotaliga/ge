---
type: Added
title: Quake III Arena's cg_nopredict and cg_errordecay
---

Quake III Arena now has `cg_nopredict 1`, which draws you only where the server last had you. It also has `cg_errordecay`, the milliseconds your view takes to glide to where the server put you after a move it answered differently (100 by default, 0 for none). The glide now runs in a straight line, as the game's own does.

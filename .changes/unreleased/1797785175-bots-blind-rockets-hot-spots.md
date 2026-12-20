---
type: Added
title: Bots fire blind rockets where a server's recorded fights were
---

A server's hot file for a map (`hotspots/<map>.hot`, grown from the matches it recorded) now tells its bots where people get hit most, and a bot holding an area puts rockets there when nobody is in sight. `sebot --hotspots=<folder>` reads the files (by default the game folder's `hotspots/`, the server's own when sebot runs beside it); a map with no file plays as before.

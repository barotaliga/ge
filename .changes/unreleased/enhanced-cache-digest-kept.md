---
type: Changed
title: A game with an enhanced cache starts its first map faster
---

Finding the enhanced cache hashed the game's packs at every start (Quake III Arena's pak0 is
hundreds of megabytes: over a second before the first map). Each pack's digest is now kept beside
the cache, by the pack file's path, size and time, and read back while the file is unchanged.

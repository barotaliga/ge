---
type: Fixed
title: Joining a Quake III Arena server no longer puts you in the level before its map has come
---

When the window fetched the level's map from the server's map repository, it had already sent one
move, so the server put the player in the level while the map was still on its way. The first move
now waits until the map is in.

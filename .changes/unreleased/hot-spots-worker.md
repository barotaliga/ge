---
type: Changed
title: sv_hotspots reads a finished match on a worker thread, and Quake II and Quake III Arena weapons are named
---

A server with `sv_hotspots 1` no longer reads the finished recording inside its frame: the file's bytes are taken at once and a worker thread reads them into the map's hot spots (a 20 minute 4on4 takes about 0.22 s to read through in a release build), then says what it added on the console. Hot spot files of Quake II recordings now name the weapon by the view model in the player's hand, and Quake III Arena recordings name the recording player's weapon.

---
title: A release build's Quake III server tells the public masters it is up; name masters of your own before a local trial
date: 2026-12-26
scope: games/shooters_edge/games/q3/net/q3_dedicated_settings.cpp, games/shooters_edge/hub
concepts: [sesv, sv-master, masters, hub, local-trial, release-defaults]
---

A hub tried by hand on local servers of each game: the release `sesv` with `fs_basegame q3` sent
its heartbeat to the community's masters. `sv_master1` to `sv_master3` default to them in a
release build, `+set dedicated 1` does not stop it, and setting them to an empty text on the
command line did not either. Pass `+set sv_master1 127.0.0.1:9` (and 2 and 3), or run the debug
build, whose default is none; then read the log for "Telling the master" before leaving it running.

Also: `pkill -x sehub` finds nothing (the process is not named that), so a new hub fails to bind
while the page shown is still the old build's. Keep each pid and stop by it.

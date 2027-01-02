---
title: A new module's rows in tools/ come first, from an MPL-2.0 session
date: 2027-01-02
scope: tools/check-plugins.mjs tools/agents-index.mjs games/shooters_edge/games
concepts: [new-module, check-plugins, agents-index, licence, KNOWN_GAPS]
---

A new classic game's module folder needs its rows in `tools/check-plugins.mjs` (`KNOWN_GAPS`, `STILL_FILLING`, `GAME_WORD`, `GAME_TEXT`, `GUARDED_IDS`) before `make agents-check` passes, and `tools/` is MPL-2.0: the session that writes the GPL module may not write them, and `lift.mjs check` fails its push. Have an MPL-2.0 session land those rows first, before the folder exists.

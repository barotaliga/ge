---
title: A pack of configs that exec each other runs with only its own files, and lays over a full save once
date: 2026-12-04
scope: engine/console/console.cpp, games/shooters_edge/games/q1/client/nquake.cpp, games/shooters_edge/client/content/install_configs.cpp
concepts: [with-files, preset, cfg-nquake, under-player, keep-defaults, full-save, branding]
---

A bundle's configs name each other (`exec configs/config.cfg`), and those names are often the
player's own files too. Run them with `Console::with_files(reader, run)`: while `run` lasts only
the reader answers `exec` (the directories, the host's reader, the fallback and a session's
`-config` file are all set aside), and everything comes back after. The saved config holds EVERY
archived cvar, so a preset run before it only gives the binds and aliases (they sit under
`keep_defaults`/`keep_alias_defaults` and are not saved); its cvar values reach the player only by
being laid OVER the settings once (turned on), after which the full save carries them. Read the
switch off the player's files before they run (`nquake_in_files`), since its cvar is not set yet
at that step. The build files may not contain a classic game's name even inside a word ("nquake"
fails `BRANDING`), so a file whose own name has it is kept under another name and renamed in the
pack.

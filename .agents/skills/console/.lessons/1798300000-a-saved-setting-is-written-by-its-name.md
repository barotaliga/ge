---
title: A saved setting is written by its name, so a gone name leaves the next save
date: 2026-11-28
scope: engine/console/cfg.cpp, engine/console/cvar.cpp, engine/console/console.cpp, engine/gamecli/settings.cpp
concepts: [cfg-save, seta, created-cvar, renamed-setting, saved-config, archived-by-seta, old-save]
---

`seta` of a name nothing registers MAKES the cvar (kCreated, archived), so a config that saved every
setting as `seta` turned each renamed or removed setting into a dead variable it wrote back
forever. Dropping created cvars from the save is wrong too: players keep their own variables (a HUD
layout, a weapon script's state) with `seta`, and the corpus holds them. The split is the writer's:
a setting the code archives is written as `name "value"` (unknown when its name is gone, so it drops
out), and `seta` only for what a `seta` made or archived (`Cvar::archived_by_seta`). A test that
looks for a saved setting finds `"\nname \"value\""`, not `"seta name"`. A file saved before this
starts with `kOldSavedHeader`; `Console::without_gone_settings` leaves out its unknown `seta` lines
as it is read. A parser of saved files (gamecli's `write_player`) reads a setting's line by
`set_name`, never by a `seta ` prefix.

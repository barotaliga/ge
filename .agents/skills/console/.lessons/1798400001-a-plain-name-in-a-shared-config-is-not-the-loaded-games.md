---
title: A per-game setting's plain name in a shared config is an old save, not the loaded game's value
date: 2026-12-27
scope: engine/console/cvar.cpp, engine/console/cvar_layers.cpp, engine/console/cfg.cpp
concepts: [kPerGame, per-game, shared-config, own-config, give_shared_to, SavePerGame]
---

The shared config is read with whichever game is loaded first, so taking its plain `demo_folders`
line as that game's would hand one game's folders to another. The registry cannot tell the two files
apart: while a config runs the plain name stays the common value unless the program says it is the
game's own file (`set_reading_own_config`), and `give_shared_to` moves the common one once. Saved
lines are always written `<game>:<name>`, which reads the same from either file.

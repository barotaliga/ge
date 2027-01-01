---
title: A player's file wins by where it lies, and that place differs by game: put one in through own_packs, never loose
date: 2027-01-01
scope: games/shooters_edge/classic/content/own_packs.cpp, games/shooters_edge/cli/files.cpp
concepts: [load-order, pak, pk3, texture-pack, loose-file, se-folder]
---

Quake reads loose files before archives; Quake II, Quake III and Wolfenstein read archives first, so a loose sound
beside `pak0` does nothing there. Pictures asked through `own_pictures.hpp` also look in the archives lying in
`textures/`; skies, crosshairs, sounds, models and maps do not. So one download may need two archives:
`textures/<name>.pk3` and `zz-<name>.pk3` (`install_pack`). `secli files which <game> <name>` answers every such
question from the same code the window runs; try it before reading the search path. `se/<folder>` is searched before
the folder it belongs to, in every game, so a file there wins even over the same folder's archives.

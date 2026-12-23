---
title: Check a translated HUD in the window, not only in the lab: the lab reads files the import leaves out
date: 2026-12-23
scope: games/shooters_edge/rtcw/hud/rtcw_language.cpp, games/shooters_edge/classic/content/import.cpp
concepts: [language, translation, import, loose-files, window-run]
---

`se-rtcw-menu --language=2` reads the install itself and showed every word in German; the window
plays from the imported copy, which had no `scripts/translation.cfg`, so its HUD stayed English until
the game's content row named the file (`Profile::loose_files`, profile.hpp). A feature that reads a file beside the packs is proven only by a run from the imported folder.

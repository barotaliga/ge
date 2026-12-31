---
title: A single player level started by a recipe waits on its briefing page
date: 2026-12-24
scope: .agents/skills/window-recipes/, games/shooters_edge/games/rtcw/client/
concepts: [recipe, briefing, spdevmap, rtcw, pointer, page-input]
---

- **`map <level>` in Return to Castle Wolfenstein stops on the briefing page**: `menu_press` says the menu
  is closed and `+attack` does nothing, since the page takes the pointer itself. The pointer moves by relative
  motion, so an X event sent to a place on the screen misses the arrow. A recipe can check that the level loads and read the
  status bar beside the page; for play, use the `se-rtcw-level` lab.
- **`map` starts the campaign's program**: a match's map is hosted from the menu's START SERVER.
- **`give` needs `spdevmap`**, and a debug window needs about 200 s of `sleep` before the level is up.

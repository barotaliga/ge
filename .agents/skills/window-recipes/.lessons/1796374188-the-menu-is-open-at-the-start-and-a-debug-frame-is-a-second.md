---
title: The menu is already open when a recipe starts, a debug frame takes a second, and the window needs a display
date: 2026-12-04
scope: .agents/skills/window-recipes/scripts/run.sh, games/shooters_edge/menu/game_menu.cpp
concepts: [recipe, menu, menu-main, xvfb, debug-build, sleep, screenshot]
---

Three things a recipe of the menus cost in the container:

- **`menu_main` toggles**: the window opens with the main page up, so calling it first CLOSES
  the menu and every `menu_select` after it finds nothing. Start with `menu_select`.
- **The debug build with sanitizers draws about one frame a second** on the software adapter.
  A `sleep` counted for a release build passes before the page has been drawn once; give each
  step several seconds, or build the release preset for the run.
- **The offscreen video driver gives the GPU no surface**: run under a virtual display
  (`xvfb-run -a -s "-screen 0 1280x720x24"`), with `SDL_AUDIO_DRIVER=dummy` and
  `ASAN_OPTIONS=detect_leaks=0`.

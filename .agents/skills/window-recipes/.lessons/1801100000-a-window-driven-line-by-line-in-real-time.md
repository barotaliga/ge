---
title: A window driven line by line in real time, fast enough to hunt in
date: 2026-12-23
scope: .agents/skills/window-recipes/, games/shooters_edge/client/
concepts: [recipe, commands-file, select-game, xvfb, xdotool, condump, quality, classic-mode, pushmenu]
---

- **`-recipes -commands <file>` takes lines while the window runs**: append one with `printf`, wait,
  look. It is the way to try a change of game (a recipe's `sleep` runs across the change) and to
  press real keys between lines (`xdotool key F6`, `keydown Up`), which `menu_press` cannot test:
  the function keys that run their binds under a menu are only seen that way.
- **`+set r_quality 0 +set fs_enhance_auto 0`** keeps it quick on a software adapter: a map in
  seconds instead of a minute of shaders, and no cache of gigabytes. Level 0 is classic mode, which
  holds the modern settings: `vid_classic 0` before trying one of those, and expect some seconds of
  a stopped window at each change of look.
- **Lines that pile up while a frame is long run in one frame**: two `pushmenu` then open only the
  last, and `menu_list` prints the page from before. Wait longer or ask again before calling it a bug.
- **Read the console with `condump`**, not the program's output, which is buffered when it goes to a
  file (`LD_PRELOAD=/usr/libexec/coreutils/libstdbuf.so _STDBUF_O=L` makes it a line at a time; an
  ASan build refuses the preload). A `HOME`, `XDG_DATA_HOME` and `XDG_CONFIG_HOME` a run keeps the player's own settings out.
- **Every command there is, alone and then with `-1 99999999999 x` after it**, one a few frames,
  finds what no page does; then change game in that same home, with what those words left set. A
  window that crashed says nothing: `dmesg | grep segfault` names the thread, and `gdb -p` attached
  before the step that kills it gives the stack.
- **`vid_geometry 500x900`** (a space, no `=`) resizes the window for the odd shapes.

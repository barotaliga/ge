---
title: A debug window loads a map in seconds with r_quality 0 and fs_enhance_auto 0
date: 2026-12-27
scope: .agents/skills/window-recipes/scripts/run.sh
concepts: [recipe, debug-build, map-load, r_quality, fs_enhance_auto, basedir, menu-pictures]
---

Pictures of the menus over a level took six minutes a window and showed only the loading console:
the debug build was relighting and enhancing each map. With `r_quality=0 fs_enhance_auto=0` on
`run.sh`'s line, e1m1 loaded in 11 s and base1 as fast, and a menu's picture is the same. `--basedir`
is for the first run only: every later run given it checks and copies the packs again (minutes for
Quake III Arena), so leave it out once the game is taken in. To look at every page of a menu, draw
them in a test with `ui::render` and `lab::write_file` for the session: 86 pages in a minute.

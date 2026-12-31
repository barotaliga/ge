---
title: A recipe run again keeps the old picture and writes name-2, so the check reads the old one
date: 2026-12-31
scope: .agents/skills/window-recipes/scripts/run.sh, engine/capture/screenshot.hpp
concepts: [screenshot, recipe, stale-picture, menu, before-after]
---

`screenshot menu_video` never overwrites: a second run writes `menu_video-2.jpg`, and a contact sheet
built from the plain names shows the pages as they were before the fix. Delete the recipe's own
pictures from its scratch folder before each run. For the page a menu opens in a level, the debug
build needs far longer than a page at the main menu: wait for the level, not a guessed `sleep`.

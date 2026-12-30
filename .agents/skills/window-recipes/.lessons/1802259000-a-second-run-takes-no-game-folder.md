---
title: Give the game's folder on the first run only, or the second waits for the packs again
date: 2026-12-30
scope: .agents/skills/window-recipes/scripts, games/shooters_edge/client
concepts: [recipe, fs-basedir, take-in, playdemo, home, before-after]
---

With `fs_basedir_<game>` on the line and anything in that folder changed, the window compares and copies
every pack before it opens the game. A `playdemo` in the recipe then runs first and says there is no such
demo, and every screenshot shows the menu or the console. Give each build its own HOME, take the game in
once, then run with `fs_basegame` alone. For a before and an after, copy the taken-in HOME for the other
build and run both at once: at quality 0 a debug window plays a recording at about five frames a second.

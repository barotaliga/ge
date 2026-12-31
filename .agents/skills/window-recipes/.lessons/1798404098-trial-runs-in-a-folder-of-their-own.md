---
title: A trial run's data goes to a folder of its own with XDG_DATA_HOME
date: 2026-12-27
scope: games/shooters_edge/client/content/data_folders.cpp, .agents/skills/window-recipes/scripts/run.sh
concepts: [trial-run, data-folder, recipe, first-frame]
---

`+set fs_data <scratch>` keeps a run's files apart, but it also sets every remembered folder aside, so
it cannot test the remembering. `XDG_DATA_HOME=<scratch>` moves the player's whole folder
(`folders.cfg` with it) on Linux. In a debug build the first level takes 20 to 40 s to come up with
the console held over the screen: `sleep 50` before a picture of a menu page, or the picture is of
the console.

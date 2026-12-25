---
title: A screenshot's name is good once a run, so a rerun of a script shows the last run's picture
date: 2026-12-25
scope: engine/capture/screenshot.hpp, .agents/skills/window-recipes/scripts
concepts: [screenshot, recipe, stale-picture, slow-frames]
---

`screenshot d1` writes `d1.jpg`; the next writes `d1-2.jpg`, also when the first was deleted
meanwhile. A script that reads `d1.jpg` then shows the old picture, which looks like a fix that did
nothing. Put the time in the name (`screenshot n$(date +%s)a`).

In a container that draws a few frames a second, a beam told every tenth of a second can miss the
frame photographed, and in the modern look a tapped `+attack` falls between two frames: hold it.

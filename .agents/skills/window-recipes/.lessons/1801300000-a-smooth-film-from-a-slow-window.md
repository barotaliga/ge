---
title: A smooth film of what only the window draws is a recording played at a tenth of its speed
date: 2026-12-24
scope: .agents/skills/window-recipes/, games/shooters_edge/client/
concepts: [recipe, playdemo, demo-speed, screenshot, film, cr-items, rtcw]
---

`-demovideo` draws the game's own weapons whatever `cr_items` says, and a software window makes
three pictures a second. What works: `record <name>` in the window, play the moment, `stoprecord`;
then `playdemo <name>`, wait for the map (15 s), `menu_press escape` if a page is up, `demo_speed
0.1`, `demo_seek <s>` a second early (the seek bar shows for a while), then `screenshot fr<n>`
every 0.3 s and ffmpeg at the rate the match clock gives.

- **Look at one screenshot before the long loop**: a seek past the end, or one sent while the map
  loads, leaves the main menu up, and every picture is of it.
- **A page of the menu left up stops the match clock** in Return to Castle Wolfenstein: two
  screenshots with one time on them mean an `escape` too many.
- **`screenshot <name>` never writes over a file** (`<name>-2`): delete the old one first.

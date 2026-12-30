---
title: A recipe's sleep holds key binds too, so real clicks reach the game only once the recipe has ended
date: 2026-12-30
scope: .agents/skills/window-recipes
concepts: [xdotool, mouse, sleep, binds, xvfb]
---

- To test a real mouse under Xvfb: let the recipe end after `map` and `profile 1000`, then drive
  `xdotool` (`windowfocus` first, there is no window manager), and let the runner's timeout end it.
- Bind the button to an alias that echoes (`alias +shoot "echo SHOT; +attack"`), or a run where no
  click arrived reads as "no freeze".

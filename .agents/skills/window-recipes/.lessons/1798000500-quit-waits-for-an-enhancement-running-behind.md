---
title: A recipe's window stays up after quit while classic enhance works behind it
date: 2026-12-23
scope: .agents/skills/window-recipes/scripts/run.sh, games/shooters_edge/classicenhance
concepts: [recipe, quit, timeout, classic-enhance, screenshot, debug-build]
---

With `r_quality` above 0 the window enhances the pack behind the game, and `quit` waits for the
stage it is in: minutes in a debug build. The pictures are written already, so give `run.sh` a
`--timeout` just past the last `sleep` and read the screenshots from the game's folder. Frames
take over a second there: leave 7 s or more between a `menu_press`, its screenshot and the next
setting, or one picture shows the next line's change. Put `r_quality` first in the recipe: the
last run's is saved.

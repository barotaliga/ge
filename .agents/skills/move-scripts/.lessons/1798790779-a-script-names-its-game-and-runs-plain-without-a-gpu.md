---
title: A script names its game, and runs at r_quality 0 where there is no GPU
date: 2027-01-01
scope: consumer-skills/move-scripts/SKILL.md, engine/input/script*
concepts: [controls-play, movement-script, game, r-quality, headless, timeout]
---

Without `game: q1` in its head `controls_play` refuses a script as "recorded in another game ()",
which `controls show` does not notice: a guide's example is proven only by running it in the window.
At the default quality the debug window takes over a second a picture on the software adapter, so a
1.6 s script had not printed one `controls` line after 100 s; with `+set r_quality 0` the same run,
the map's load included, took 26 s. `timeout` kills `xvfb-run` and not the game: put a second
`timeout` in front of the program itself.

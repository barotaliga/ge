---
title: A long sleep holds the console lines a Quake III join needs, so sleep in short steps
date: 2026-12-21
scope: games/shooters_edge/games/q3
concepts: [recipe, sleep, join, screenshot, quake3, console-buffer]
---

`sleep` holds the whole console buffer. Quake III Arena's `map` joins its own server through lines
in that buffer, so `map dm2` then `sleep 130` shows "awaiting challenge" after 130 seconds, however
long the sleep. Write `sleep 3` twenty-five times instead: the join moves on between them. A
picture asked for right before `quit` is lost when a frame takes a second, so sleep twice after it.

---
title: A slow window filmed frame by frame shows the wrong frames a fast one hides
date: 2026-12-30
scope: games/shooters_edge/client
concepts: [loading-screen, held-console, window, film, xvfb]
---

What stands in for the world (the loading screen, a held console, the menu, a game's own pointer) is
decided by several stages of one frame, and a wrong one lasts a single frame: unseen at 60 fps, a
second long on the software GPU. Film the window whole (`xvfb-run`, `ffmpeg -f x11grab -framerate 3
-fps_mode passthrough`) with a recipe that changes state mid-load (`menu_main` two seconds after
`map`), and keep only the frames that differ. It found the console held down over a menu just opened,
the old load's words after a copy, and a bar left at 92 % for the next map.

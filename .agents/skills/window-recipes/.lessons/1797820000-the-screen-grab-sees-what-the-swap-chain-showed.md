---
title: The game's screenshot reads the frame before it is shown; grab the virtual screen to see what the window showed
date: 2026-12-20
scope: games/shooters_edge/client/window/window_cvars.cpp, engine/gpu/surface_side.cpp
concepts: [recipe, xvfb, screenshot, import, native-presenter, vid-sidepresent, swap-chain]
---

`screenshot` copies the surface's frame target, so it looks right even when the frames never reach
the window (a second swap chain, `vid_sidepresent 1`). To prove what the window showed, run the
recipe in the background inside the same `xvfb-run` and grab the root window with ImageMagick's
`import -window root` at a few times while the map is up (a wrapper script: run.sh in the
background, `sleep 30; import ...` in a loop, `wait`). A black grab after the recipe's `quit` is
the window gone, not a failure: grab before the last `sleep` ends.

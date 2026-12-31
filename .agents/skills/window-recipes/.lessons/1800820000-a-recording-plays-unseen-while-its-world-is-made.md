---
title: A recording plays unseen while its level's world is made, and a first run only takes the packs in
date: 2026-12-03
scope: .agents/skills/window-recipes/, games/shooters_edge/client/window/main.cpp, games/shooters_edge/client/content/take_in.cpp
concepts: [recipe, playdemo, demo-speed, world-load, take-in, sleep, debug-build, quake3]
---

Three things made a recipe on Quake III Arena's recording show nothing for an hour of tries:

- **The first run with a new `--basedir` only copies the packs in.** The copy runs on its own
  thread while the recipe's `sleep`s pass, so every `map` and `playdemo` meets Shooter's Edge's own
  empty folder. Run the recipe twice; the second run opens the taken game at once (its log's first
  line names the game and the data folder).
- **A recording's clock runs while its level's world is made.** The window draws no frame until
  the world is ready (the log's last line counts `0 frames`), and in a debug build on the
  software adapter a large level's world takes over a minute, longer than a short recording.
  Set `demo_speed 0.02` before `playdemo`, sleep through the load (150 s here), then set
  `demo_speed 1` and take the pictures. `sleep` is wall time, so commands that came due during a
  stall all run on the first frame after it.
- **The title's menu no longer stays over a recording started from a recipe**: `playdemo` closes
  it (the skill's rule), so no `menu_press escape` follows it.

`$recipe_out` is taken whole: `screenshot $recipe_out-start` names the file with the dollar sign
in it. Give fixed names when a recipe takes more than one picture.

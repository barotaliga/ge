---
title: Hold a game's window to its renderer's lab from the same eyes, and know what the reference frames left out
date: 2026-12-03
scope: games/shooters_edge/client/world/world_materials.cpp, games/shooters_edge/games/q3/labs/gpu_se_q3_world_lab.cpp, games/shooters_edge/labs/gpu_world_views.hpp
concepts: [window, world-draw, lab, pixel-match, within-4-levels, doors, entities, shared-views, gpu-client, test-link]
---

- A renderer proven in its own lab is not yet what a player sees. The window's lab makes the
  world with `create_world_draw` and draws with `draw_world`, nothing of its own, and scores
  from the SAME eyes as the renderer's lab: the views and the scoring are one file both labs
  include (`labs/gpu_world_views.hpp`, the shell's since), lifted out of the first lab, whose smoke digest must not
  move.
- When the window scores under the lab on a few views, look at the sheet before the code. Here
  it was three closed doors: the game's frames were taken with its entities left out, the lab
  drew none, the window stands them at rest. The lab's own switch (`q3-look --models=1`) gave
  the window's numbers, which is the proof; the row's table has all three columns.
- A handful of pixels still differ between the two (6 of 307,200 at most). Say so and say it was
  not traced; do not explain it with a guess.
- A client source that includes the GPU's headers goes in the game's GPU client list AND in the
  no-GPU glob's exclude list, or the headless library fails to compile it. A test that includes
  such a header links the GPU client library by the include rule in `tests/CMakeLists.txt`
  (`<game>/client/world_(fx|materials)`): a new header there needs its name in that rule.
- A directory move that lands on main under an unpushed branch: merge main, run the move's own
  script, then grep the NEW files for the old spellings the script could not know (a header the
  branch added).

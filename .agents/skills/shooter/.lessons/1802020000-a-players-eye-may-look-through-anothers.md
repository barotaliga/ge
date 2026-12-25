---
title: A recorded player who waits looks through another's eyes, and the frame names that other
date: 2026-12-25
scope: games/shooters_edge/rtcw
concepts: [rtcw, demo, follow, limbo, replay, autotrack, se-alone, guard]
---

- `DemoState::player` is whose view the frame shows, not whose recording it is: a dead player in the
  queue follows a team mate. Ask the stream's own client number before making another eye, or the
  whole file is converted again on every frame and the window hangs.
- The tests' scripted matches have no such wait. Record a real one (`sesv +set fs_basegame rtcw
  --offline --record=<file> +set bot_minplayers 6 --for=300`, about 20 s) and watch it in the window.
- A file of this module that reads another game's `defs/` includes them, `q1_built.hpp` too, only
  inside `#if SE_BUILT_Q1`. Only `make se-alone GAME=rtcw` finds a miss before the merge queue does.

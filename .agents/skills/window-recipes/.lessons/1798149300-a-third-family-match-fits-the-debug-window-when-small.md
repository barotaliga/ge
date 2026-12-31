---
title: A Return to Castle Wolfenstein match fits the debug window only when the window is small and alone
date: 2026-12-24
scope: .agents/skills/window-recipes, games/shooters_edge/client/remix/remix_pictures.cpp
concepts: [recipe, hostdedicated, memory, vid-geometry, r-scale, attract, crosshair]
---

`hostdedicated mp_beach` in the debug window at 1280x720 takes over 7 GB and does not finish loading in six
minutes; beside another window the kernel kills it. `vid_geometry=640x400+0+0 r_scale=0.25 r_quality=0`, run
alone, is in the match 45 s after the join.

A game with an attract recording holds every `cr_` change until that recording's world is made (Quake about
60 s, Quake II about 90 s): sleep past it first. The crosshair can then be judged in the recording, no `map`
needed; a slow window writes a screenshot some frames late, so sleep 6 between a setting and its picture.

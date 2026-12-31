---
title: A jump in a recording is checked standing still, just after a death and long after it
date: 2026-12-30
scope: games/shooters_edge/games/rtcw/client/gpu_rtcw_things.cpp, games/shooters_edge/games/rtcw/labs/gpu_se_rtcw_deaths_lab.cpp
concepts: [seek, jump, frozen, corpse, death, paused, forget, demo]
---

Two faults look alike in play. A drawer that is not told of a short jump forward lays the dead man from
the pose he had before it. One that is told forgets everything, meets him dead, and plays his death from
its first frame, which stands him up. Paused, both are a dead man on his feet.
`se-rtcw-deaths --jump=<seconds>` stops the clock after the jump and draws it untold and told: run it at
0.3 (the first fault) and at 3 (the second). What the picture alone must know goes beside the motion,
not into `RtcwFigureMotion`: the server steps that for its hit boxes and saves it.

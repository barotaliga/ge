---
title: A replay needs the step's phase, and a first frame of no length
date: 2026-12-31
scope: games/shooters_edge/client/window/main_controls.cpp, games/shooters_edge/client/window/main_frame.cpp
concepts: [controls-recording, play-back, fixed-step, drift, step-phase]
---

Rules that step on their own under the pictures give another path when the first picture falls
elsewhere in a step: 4 units off in Quake, and 136 in Quake II once a wall was met a step later. Two
things made it 0.01: how far into a step the recording began is kept (`step`), and the frame a
play-back begins on passes no time (`MainLate::play_begins`), since its length is not the
recording's. `deck.playing()` is true while the map still loads, so it does not name that frame.
A recipe's `sleep` holds the key binds: press keys only after the recipe has ended.

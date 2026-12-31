---
title: A shared effect judged at the wrong moment looks broken
date: 2026-12-24
scope: games/shooters_edge/games/rtcw/client/rtcw_shared_fx.cpp
concepts: [shared-effects, explosion, muzzle-flame, picture, se-rtcw-level, back]
---

The shared explosion seemed to be smoke alone, and the shared muzzle flame a black star. The first was the
picture's fault: it was taken 0.45 s after the blast, when the fire is over (`se-rtcw-level --back=0.35`
shows it). The second was real: by day the flame fades its cover slower than its light. Before
judging an effect, take it at three moments of its life, and by day as well as in a cellar.

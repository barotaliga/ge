---
title: A staged player nothing hurts stands on no side, in a warmup, or behind the entry shield
date: 2026-12-26
scope: games/shooters_edge/games/rtcw/labs
concepts: [se-stage, stand, warmup, invulnerable, friendly-fire, v-jolt]
---

- In a team game `--stand=1` must put the camera on a side (`StageHooks::armour` types it), end the
  warmup and take off the shield of one who just entered; `stage_hooks_rtcw.cpp:place` does all three.
- Bodies aimed level hit the head: Wolfenstein then reddens the whole view and hides its motion. Pitch
  the bodies 5 degrees down for a film of the tip.
- `v_jolt 0.01` against 1 shows what the jolt itself does: the game's own kick is left out of both.

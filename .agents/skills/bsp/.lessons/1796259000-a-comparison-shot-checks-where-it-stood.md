---
title: A comparison shot of a 46 map is trusted only after reading back where the original stood and what it left on the frame
date: 2026-12-03
scope: games/shooters_edge/games/q3/labs/gpu_q3_look_lab.cpp, kits/bsp/app/material_portal.hpp, porting/parity/q3-look/shots.sh
concepts: [q3-look, comparison-shot, portal, mirror, door, teleporter, entities, score]
---

Three ways a frame of the original game lied while the portal views were scored, each of which
read as a bug of ours for a while:

- **The player was not where the view list put him.** A spot inside a teleporter's trigger sends
  him to its destination, a spot in the air drops him out of the map, a spot in solid puts him
  back at a start. The frame's own record (`<name>.json`, `state.origin`) says where he stood; the
  lab draws from that record, so both pictures agree with each other and neither shows what was
  meant. Read the origin back before believing a score. The `q3-look` lab's table of the map's
  portal surfaces (middle, normal, range, what stands there) is the place to pick a spot from:
  stand along the normal, inside the range, and outside any trigger.
- **With entities switched off the original still shows a closed door.** The area behind a closed
  door is shut, nothing is drawn there, and the frame is not cleared, so the door's pixels from
  before the switch stay. A view that looks at a door, directly or through a portal camera, is
  taken with entities drawn (`shots.sh ... all`) and scored with `--models=1`.
- **A swaying portal camera reads the clock.** Its roll moves up to 12 degrees a second, so ours
  is drawn at the frame's own game time (the record's `time`), never at a round number.

The first surface the frame looks through is chosen by the first corner of each triangle (its
normal for "faces the eye", its distance for the range), not by the surface's middle: a test that
stands an eye exactly at the range from the middle fails by the corner's extra distance.

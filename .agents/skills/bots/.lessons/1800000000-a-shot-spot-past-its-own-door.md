---
title: A shot button's spot is reached without what it opens, never on a mover, and secret doors are its doors
date: 2026-11-29
scope: plugins/shooterbots/way_gates.cpp, plugins/shooterbots/buttons.cpp, plugins/shooterbots/pilot.cpp
concepts: [shot-button, shotplace, way-shot-sides, sink, ridden, func-door-secret, button-opens, mover, wait]
---

- `way_shot_sides` re-seeks a shot button's spot only when the spot is unreached. On hip1m5, the
  spot under the ceiling button WAS reached, but only by riding the pillar the shot sinks (a sink is
  kept open to the search as a lift). So the bot waited at the pillar for good. A spot whose way
  rides one of the step's own doors now counts as unreached (walk the search's `prev` chain). Then
  the bot shot from (1984,-1040) and rode up.
- Never pick a shot spot on a mover's top (`NavNode::mover >= 0`). `way_face_shot_buttons`
  already skipped them, but `way_shot_sides` didn't. On hip1m1 it sent him to a lift's floor at its
  foot, with the lift up, and he stood over the shaft.
- A button's doors (`ButtonSpot::doors`) counted only `func_door`. A secret door opened through a
  relay (hip1m1's exit walls, t685 to t686) was left out, so the button's step stayed done while
  the walls shut again. `button_opens` takes `func_door_secret` too (tested).
- A ridden mover (lift, sink) is never barred by a wait, because it "comes". The pilot now bars one
  that stays still through 6 times `wait_s`, by its `absmin` at the wait's start. That only helps
  while the way keeps the same goal. On hip1m5 the goal flipped every 0.5 to 2 s, which reset
  `wait_s`. So also look at the way, not just the pilot.
- hip1m1 is still open: no node the bot reaches sees the exit button's under-face at z -119, so
  the step is left for good and the exit is reached only while doors are hoped open.

---
title: A button kept to one press node strands him when that node goes out of reach, and moving it in the 100% run sends him round loops
date: 2026-11-29
scope: plugins/shooterbots/buttons.cpp, plugins/shooterbots/way_parts.cpp
concepts: [button-node, press-nodes, way-button-nodes, kpressnear, e1m1, r2m5, one-way-door]
---

- `ButtonSpot.node` is the nearest node that sees the button. On e1m1 beside people that was a
  sill by the pool he could not reach after a one-way door shut, so the plan waited for it
  forever. A button now keeps up to 16 nodes it is pressed from (`press_nodes`), and a step whose
  node is unreached for `kWayButtonAway_s` moves to a reached one (`way_button_nodes`).
- Unreached can be a moment: r2m5 starts with him falling, so a node moved at once took a worse
  node for good. Keep a clock (`away_since`) before you move anything on "not reached".
- A node that "sees" a touch button is not one that presses it: r2m5's button at z -36 was seen
  from a floor 68 under it. Only the best node keeps the `kPressRise` slack; the others need
  `kPressNear` (40).
- Gate the move on a door worth opening (`w.gain`) and skip the 100% run: there every button is a
  step, and r2m5's outside button, moved, pulled him round a 140 s loop and cost the exit at 900 s.
- Party runs (`--party=3 --beside=1 --god=1 --complete=0 --seed=1 --map-seconds=600 --plan=1`)
  and complete runs exercise different passes; a fix aimed at one needs both regression sets.

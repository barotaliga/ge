---
title: A monster left is left with its pack, or each one hands the chase to the next
date: 2026-11-30
scope: plugins/shooterbots/way_parts.cpp
concepts: [way-leave-prey, pack, zombie, shot-spot, prey-spent, e1m3, plat, hip2m1, hipend]
---

- e1m3's 250 s loop: four zombies on a ledge (330 -616 -288) that no reached node stands by, each
  given the same shot spot (552 -752 -328, `way_shot_spot`). The route there rode a plat up and
  walked off its top, so he never held it. Each zombie's own clocks (spent, given up) ran out in
  turn and the next started fresh. `way_leave_prey` leaves every monster fought from the same
  node with the one left. The stood-still rule did not catch it: the plat kept him moving.
- To find which node a monster is fought from, the plan's "monster to X" is that node, not the
  monster. A probe in `way_shot_spot`/the prey loop printing the monster's origin, its nearest
  node and `reach(n)` told the shot spot from the nearest node in one run.
- Tried and dropped: fighting a monster whose nearest node is on a mover (in its box, on its top,
  ridden to) from the reached floor beside it. It changed nothing on e1m3 but made hip2m1 finish
  (48 to 53) while hipend lost its finish: its boss became a prey at once and was chased ahead
  of the trigger that ends the map, and r2m5 lost 22 kills. Worth another look for hip2m1 alone,
  with the boss kept out (a monster the map's end kills).

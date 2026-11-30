---
title: While every door is hoped open, a pit whose door out is still shut is still a trap for the chase
date: 2026-11-30
scope: plugins/shooterbots/way_through.cpp, plugins/shooterbots/way_gates.cpp
concepts: [hopeful, held-trap, shut-trap, prey, campaign-finishes, e1m4]
---

- With nothing to do for `kWayIdle_s`, a complete run takes every door as open for
  `kWayHopeful_s` (`hopeful_until`): the plan bars none, so `shut_trap`, built from the barred
  doors, comes out empty. On e1m4 that was the moment he dropped from the 1128 floor into the
  ogres' pit to chase one, and the pit's door out (*40, opened only by a trigger in the water
  room below) had never fired: he stood against it for the last eight minutes.
- The fix keeps a second list, `held_shut`, of the doors shut with no hope taken, and its traps
  (`held_trap`, `way_shut_trap` over that list). The prey loop skips a monster in one
  (`way_prey_trapped`) as it skips one in a pool he cannot climb out of. Steps still use the
  plan's own `shut_trap`, so a hopeful retry can still try a lift held shut at rest.
- `shut_trap`'s header comment already named this e1m4 case, but only the steps read it. When
  a comment says a guard covers a case, check every loop that can send him there, including
  the prey loop.
- To find out why a door reads as passable, look at the "(N shut)" count on the plan's lines.
  It fell from 6 to 4 just as the chase began: the hopeful window opening.

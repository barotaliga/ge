---
title: A bot with no goal roams off a rising lift, and a guard blind to movers brakes a proven walk
date: 2026-11-28
scope: plugins/shooterbots/way_hands.cpp, plugins/shooterbots/pilot.cpp, plugins/shooterbots/pilot_movers.cpp, games/shooters_edge/q2/bots/q2_unit.cpp
concepts: [way-hold-on-mover, board-free, brink, lift, train, crack, quake2-mirror, keys-by, boss1]
---

- boss1's first lift: its button is pressed from on it, then the plan has nothing left there, so
  he roams while it rises and walks off its edge or rides it back down (0 of 8, every run). With
  no objective on a moving mover he is now walked to its middle and held there till it stops
  (`way_hold_on_mover`). Quake II's mirror leaves `groundentity`, `solid` and `movetype` unset:
  the mover under him is found from the edicts' boxes (`absmin`/`absmax`, `modelindex > 0`).
- A bot pressing nothing for minutes while the pilot says "walking the route": print the fighter's
  `keys_by` (the last layer that changed the keys) and the bot's `set_by` beside the command
  after each hand; here `brink` let go of every key toward boss1's train at its stop.
- The walk onto that train is proven by the move at a run that flies a 56-unit crack over the
  lava. The brink guard's traces take in no mover in Quake II, so it saw only the lava. A walk
  that boards a moving platform from off it, with the platform at its stop, now sets
  `brink_free` (`board_free`, on for the Quake II unit only). Widening the guard's own mover-top
  check a player's width past its step did nothing: the way north of the ledge is a pit the
  train never covers, so the guard braked that side of the wish anyway.
- `ge map slice` caps a side at 400 cells, so a fine slice of a big map needs `--step=10` and a
  crop of the grid in a script; a `--near=x,y --radius=r` window would have saved three tries.

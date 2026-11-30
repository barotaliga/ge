---
title: A floor that sinks only on its button always reads as raised from its foot; never wait it out
date: 2026-11-29
scope: plugins/shooterbots/pilot.cpp, plugins/shooterbots/pilot_movers.cpp, plugins/shooterbots/map_nav.cpp
concepts: [ride-out-from-under, under-raised, sink-lift, navmover-sinks, e1m1, co-op]
---

- A sinking floor (`sink_lift`, a `func_door` with angle -2) has its nav `rest` at the bottom,
  where it is boarded. At its real rest it stands up, so `under_raised` is true for anyone at its
  foot. A plat comes down by itself; this floor comes down only when its button is pressed. With
  `ride_out_from_under` the bot waited off the shaft for it, and the plan flipped between the
  button and the trigger above for six minutes (e1m1 beside, 12 of 23). `NavMover::sinks` keeps
  such floors out of the wait.
- Two fixes that each pass alone can break each other: #1702 was measured on a main without
  #1700, and the two together lost e1m1 beside. Rerun a shared regression set on the main you
  merge into, not the one you branched from.
- The campaign runs need the release `labs`: the debug ASan build runs a 600 s party map past the
  1500 s timeout, which kills it before its `done:` line.

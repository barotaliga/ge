---
title: The pilot's swim branch comes before its mover wait; a lift parked over a pool floor needs swim_waits
date: 2026-11-28
scope: plugins/shooterbots/pilot.cpp, plugins/shooterbots/pilot_movers.cpp
concepts: [pilot, swim, pool, lift, plat, mover-in-way, under-plat, swim-waits, wait, e1m2]
---

- The pilot's link chain tests the swim branch (`l.kind == swim`, a swim node at either end)
  before `mover_in_way`'s wait, so a swimmer never waited for anything. On e1m2 the pool's only
  way out is the middle lift, boarded from the pool floor; parked up, its box holds that floor
  node and every bot swam round it for minutes. `swim_waits` checks the raised-plat case in the
  water only (`mover_in_way(..., under = true)`) and takes the wait branch.
- Turning `under_plat` on for Quake's walkers too (Quake II's bots have it) fixed the pool as
  well but cost e1m1 its finish (the lift by the exit). Scope a fix to the medium it was found
  in: in the water only, 36 runs moved on e1m2 alone.
- Find a knot's cause by printing, each half second, the pilot's mode, the link it is on (both
  nodes with `swim`, `wet` and `mover`) and the mover's box: a floor node with `mover` set at
  z 92 under a lift standing at z 72..274 says it at once.

---
title: A stair of doors that sink for good is floor where they sink to, and e1m6's pit is crossed on a beam
date: 2026-11-30
scope: plugins/shooterbots/map_nav.cpp
concepts: [sunk-step, sunk-stair, sinking-stair, pillar, e1m6, e1m3, mover, beam, trap-pit]
---

- e1m6's stair down to the lower floor is eight `func_door` pillars (angle -2, wait -1, each its
  own lip) that stand flush with the floor until a trigger far above sinks them for good. The nav
  took each as a mover and left it out of the world, so the stair's nodes formed on the pit's
  floor under the pillars. Standing on a sunk pillar, the pilot waited on the next one (edict 53,
  model `*15`) from 170 s to the end. A named door that sinks straight down for good, with room
  to stand on its top at rest and sunk, is now put in the nav's world where it sinks to and left
  out of the movers (`sunk_step`), but only as part of a stair: three or more doors of one name
  sinking by different lips (`sunk_stair`). The room-over-its-top check alone let in a lone gate
  (hip2m1's tall bars before the key, which three buttons sink; one on r2m5): taken as open
  floor, the plan stops pressing what opens it. e1m3 has the same kind of stair (t12, five).
- `ge map ents <map> --near=` and the plan's "route blocked by ent N" name an edict; the door's
  `model` (`*15`) is how to find it in the entity list, not the block index.
- With the stair walkable, e1m6 stops next at the spike pit (x -304..-48, y 737..927). It is 256
  across at floor level and crossed only on a zigzag beam about 16 wide whose top sits 8 under
  the floor. A fall lands on a teleport back east (t12). The bot reaches the beam's second corner
  and falls off it there, is sent back, and tries again for the rest of the map. Vertical
  slices (`ge map slice --x=` at step 8) show the beam as `##` pairs at z -21..-13, and `--z=-16`
  at step 8 shows its zigzag from above.

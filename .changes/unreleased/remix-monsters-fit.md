---
type: Fixed
title: Quake II's monsters no longer start stuck in walls in Quake's campaign
---
Under classic remix, Quake II's gladiators took the hell knights' niches in e2m3 and started stuck inside the walls, because their box is bigger. A monster that doesn't fit where the map placed it now moves to the nearest place it fits, or takes a smaller box until it walks out. A new lab, `se-monsters-stay`, checks every monster on each map, skill and monster set.

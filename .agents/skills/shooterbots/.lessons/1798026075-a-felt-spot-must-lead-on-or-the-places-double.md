---
title: A spot felt out beside a gap counts only if his body gets a whole column on from it, or the places double
date: 2026-12-23
scope: kits/shooterbots/way_water.cpp
concepts: [way-finding, narrow-gap, flooded-opening, tight-spot, places, cost, se-way]
---

Spots off the grid (`kWayTight`) are kept to half a unit, so each one made for nothing breeds more:
the first form of the flooded opening took one map from 37,000 places to 67,000. Three rules brought
it back to 38,600: no spot where the play is wide enough for a place of the grid, a spot only if the
whole next column is free from it, and only a tight place goes on along its own line. Watch the
`places` column of `se-way --trips=30` over all the maps, not only that the new test passes. The
same runs showed that a leg which takes another's place must be filled through what `WayLook::add`
gives back, never `legs_.back()`: a ladder's leg had lost which way its rungs face.

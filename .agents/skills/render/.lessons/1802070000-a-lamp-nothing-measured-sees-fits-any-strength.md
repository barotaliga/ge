---
title: A white spot under the living light is a learnt lamp no measured wall holds: replay the solve apart
date: 2026-12-24
scope: engine/relight/learn.cpp, engine/relight/solve.cpp
concepts: [living-light, glare, learn_lamps, forget_unseen, dim_near, lightmap, replay, outlier]
---

A least-squares fit says nothing of a lamp whose tiles give it almost no light: any colour, however
great, explains them. It came two ways: a reach cut until the tile it was learnt from lies at its very
end (then no tile sees it and nothing dims it), and a lamp whose near faces have no lightmap
(area 0), so its nearest MEASURED tile is metres off. Print for each lamp what was said, what was
learnt, the tiles that see it and the nearest measured one, and sort by the strength.

Do not iterate in a game's window: write the scene and every answer of the `MoodSample` to a file once
(a minute a map with `build_field` instrumented), and replay them in a small -O2 program linking only relight,
bake, core and save. A solve then takes 3 to 90 s and old and new are compared tile by tile over many maps.
Compare the tiles' light, not only the lamps: the gatepost's lamp learnt a modest 38 and still burnt its post.

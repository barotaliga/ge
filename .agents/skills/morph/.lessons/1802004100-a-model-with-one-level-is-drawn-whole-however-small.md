---
title: A model with one level of detail is drawn whole however small; time a full match, not one model
date: 2026-12-24
scope: kits/morph/coarser.hpp, games/shooters_edge/games/q3/client/q3_own_items.cpp
concepts: [level-of-detail, coarser, triangles, timedemo, cr-items, frame-cost]
---

Our weapons and items (up to 2,500 triangles each) looked cheap one at a time and cost a full match
20% of its frame, for a third-family game's own things bring coarser levels and ours had one.
`morph::coarser` makes them at the read. To price a set: record a match with bots from above
(`record`, `setviewpos`), play it with `se -timedemo`, and switch each part off in a scratch build;
two runs of the same thing agree within 1 ms, so one run of each part is enough.

Our models' skins are cut into many small pieces (every bevel is one), so folds that only follow the
cuts stopped at two thirds of the triangles: a vertex may cross a cut if it takes its place in the
skin along, at a price (`kSlide`); too low a price loses painted details. Look at each level at the
size it is drawn (`r_lodbias -2|0|2` on one spot), beside the test's counts.

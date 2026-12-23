Status: open
Milestone: **Return to Castle Wolfenstein's walls all drawn where the original draws them**: black gaps in crypt1 and castle
Exit: crypt1-3 and castle-7 hold over 99.5% within 16 levels, with no black gap in ours (`original_tour.sh --game=rtcw --maps=crypt1,castle`)
Labs: `se-rtcw-world`, `se-map-tour`

Found by M77de's tour, 2026-12-23. In crypt1-3 (97.8%) ours has black strips where the original has
stone: the edge of a pillar, two sides of a niche and a wedge of the floor. castle-7 has one at the
lower right. The tour writes both places in its `spots/`. To be settled first: whether the pieces are
missing in play as well (`se-rtcw-level` at the same spot), or only from this lab, which leaves the
maps' doors out and may take these for doors.

Status: done
Milestone: **Pieces that thin out, soft shades and wading rings in Quake, Quake II and Quake III Arena**: decided against; none of the three takes them
Exit: the owner has answered whether the three games take the effects, and the answer is written here
Labs: none; nothing was built, and `detail-moving` holds the shared part

**Not wanted in these games** (the owner, 2026-12-23). Nothing was built: the three games neither call the
effects nor have a setting for them, and the modern look is where their better picture comes from. Do not
start this row again unless the owner asks for it.

The effects stay shared code any game may take up (`engine/detail/thinning.hpp`, `shades.hpp` and
`wading.hpp`; `docs/detail.md`, M77cy). A lifted feature reaches another game only when the owner says so
(the `lift` skill).

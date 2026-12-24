Status: done
Milestone: **Quake III Arena's one-off sounds carry as far as in the original**: shots, steps, doors and voices whole within 80 units and gone at 1330, as its loops are (M77gq)
Exit: sounds measured at several distances in the original and here give the same curve within half a decibel; no other game changes
Labs: none of its own: `shooters_edge_loop_law_test` holds the curve

**Measured (2026-12-24)**, as a part of the loudest. The original's is read off its mixer while it plays the
recording `four`; ours is the playback's output held by the test.

| Units away | 139 | 291 | 494 | 698 | 854 | 1056 | 1287 | 1399 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| The original | 0.94 | 0.83 | 0.66 | 0.50 | 0.37 | 0.21 | 0.03 | 0 |
| Ours before | 0.86 | 0.71 | 0.51 | 0.30 | 0.15 | 0 | 0 | 0 |
| Ours now | 0.95 | 0.83 | 0.67 | 0.51 | 0.38 | 0.22 | 0.03 | 0 |

The game's adapter states it (`GameAdapter::once`, `once_fall` in `games/shooters_edge/classic/loop_law.hpp`);
every other game keeps the sound message's own fall-off. The channels fall off from the ear out, so within
80 units a sound rises up to a sixteenth (half a decibel) over whole, where the original holds it level.

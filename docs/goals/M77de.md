Status: done
Milestone: **Every classic game's maps held to its original at many spots**: what M77cf did for one game as one tool for all of them
Exit: one command picks a map's spots from its materials, takes the original's pictures of them in one start a map and scores ours, for Quake, Quake II, Quake III Arena and Return to Castle Wolfenstein; each game's worst views are listed in its row
Labs: `se-map-tour`, `se-original`, `se-rtcw-world`

`games/shooters_edge/labs/original_tour.sh --game=q1 --install=<folder> --maps=e1m1,e1m2` does it all
(the `classic-compare` skill, § A whole map from many spots). The spots come from `map_tour.hpp`: places
where the map's things stand, eight ways round, chosen so that most materials show between them.
(Quake III Arena's run is M77fd.) The original is started once a map and flown from spot to spot. Ours is drawn by `se-map-tour`
(Quake, Quake II) or by the game's own world lab, and one table lists every view, the worst first.

## Scores, 2026-12-23

Pixels within 4 and within 16 levels of 256 of the original's, averaged over the views.

| Game | Maps | Views | Within 4 | Within 16 | Worst views, and why |
| --- | --- | --- | --- | --- | --- |
| Quake, `vid_ref gl` | start, e1m1 to e1m8 | 72 | 97.7% | 99.5% | e1m7-5, e1m2-4, e1m5-6 (the sky, M77ez); e1m8-5, e1m7-7, e1m5-3 (M77fb) |
| Quake, `vid_ref soft` | the same | 72 | 98.7% | 99.5% | e1m7-5, start-2 (a trace of M77ez) |
| Quake II, `vid_ref gl` | demo1 to demo3 | 24 | 99.4% | 99.9% | none under 99.5% (after M77ey, M77fc) |
| Quake II, `vid_ref soft` | the same | 23 | 99.7% | 99.9% | demo2-2, 99.2% (after M77ex) |
| Return to Castle Wolfenstein | 8 of the campaign's, 4 of the matches' | 96 | 99.4% | 99.7% | crypt1-3, castle-7 (no fault of ours, M77fe); escape1-2, escape1-8 (cloud ripple, M77dd) |
| Quake III Arena | 35, all of pak0 to pak6 | 280 | 99.97% | 99.98% | q3dm0-3, q3dm3-6 (rooms behind shut doors; after M77fd) |

Quake's rows were scored before M77ez and M77fb; after them `vid_ref gl` holds 99.6% within 4 levels and
99.7% within 16, `vid_ref soft` 99.0% and 99.6%.

Quake is the shareware episode and Quake II the free demo, the packs that were at hand.

Not faults of ours: e1m6-5 (82.1%, a trap's shot in flight lights the wall), the lava balls' glow in
e1m8, a trail of sparks in start-2, and in Return to Castle Wolfenstein the rooms behind shut doors
(xlabs-5, escape1-7, escape1-1, mp_base-6, castle-7), dam-7's searchlight and crypt1-6's fire. No setting of the original's turns those off, so read a red
disc or a dotted line in a sheet as a thing before you call it a fault.

Neighbours: M77cz (one lab that stages a served level) and M77cs (HUD labs scored against pictures)
share its table and its pictures of the original; this row is the empty map at many spots.

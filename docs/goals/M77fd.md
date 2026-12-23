Status: done
Milestone: **Quake III Arena's maps toured beside the original**, the one game M77de's tool had not been run on
Exit: `original_tour.sh --game=q3` has run on ten maps and its worst views are listed here, each fault with a row
Labs: `se-q3-world`, `se-map-tour`

Done 2026-12-23, on 35 maps (every one in pak0 to pak6 but the test box), eight spots each. The game
has one renderer, so there is one classic look.

| | Within 4 levels | Within 16 | Views under 99% within 16 | Worst view, within 4 |
| --- | --- | --- | --- | --- |
| First run | 99.62% | 99.76% | 20 of 280 | q3dm2-8, 88.6% |
| Now | 99.97% | 99.98% | 2 of 280 | q3dm0-3, 97.6% (a shut door, below) |

What was wrong, all of it fixed here:

- **Every flame.** `r_fire_speed` (2.5 in this game, on purpose) was not held by classic mode. It is
  now, at 1. The same 2.5 was the default of the struct Return to Castle Wolfenstein reads, whose
  flames ran as fast with no setting for it; they now play as scripted (crypt1-6: 97.4% to 100%).
- **The flags and banners** (`deformVertexes normal`), whose shine crawled over a noise of our own.
  It is the original's field now (`kits/brush/app/lattice_noise.hpp`), on the CPU and in the shader.
- **Flickering lights** (`rgbGen wave noise`) stood still at their base. They read the same field.
- **The comparison**: ours drew doors, lifts and buttons, which the original leaves out
  (`se-q3-world --movers=0`).

What is left is no fault: q3dm0-3, q3dm3-6, pro-q3tourney4-2, q3dm14-5 and q3dm14-2 look at a doorway.
The original leaves out the room behind a door that is shut, and the door itself is not in these
pictures. q3tourney4-5 (99.6%, a lit green panel) and q3dm10-2 (99.9%) are within 16 levels but for a
few pixels.

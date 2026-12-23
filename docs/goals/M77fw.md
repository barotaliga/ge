Status: open
Milestone: **Return to Castle Wolfenstein's thinning pieces, soft shades and ripples on the shared part**: its broken pieces, the shades under its figures and the ripple round a wader go through `engine/detail`, and its own code for the same is gone
Exit: the module keeps only its numbers, its names and its cutter; the classic look unchanged to the pixel; a piece half gone, a figure on stairs and a wader pictured on real maps beside before
Labs: `se-rtcw-level`

A session that writes only GPL-3.0-or-later code. The facts, in the map's unit, are in
`docs/clean-room/thinning-shades-ripples/answers.md`; one unit is 0.025 m, and `engine/detail` works in
whatever unit it is handed as long as every length in the law is in the same one.

1. Pieces: a `ThinLaw` a kind (body parts, hats and shards 1 s; wood, rock, metal, brick, cloth 4 s; bone
   and rocket tubes 5 s; map glass 0) with the default powers; `make_thin_book` over the materials at
   load, a moving layer's first picture handed in. Round the shares to 0..255 at the draw. A material
   with no picture: the surface goes at the start of the thinning, but debris wearing a map's picture
   falls back on its model's.
2. Shades: a `ShadeLaw` for the campaign and one for the match (their caps, halves and spans differ);
   the pale heights are the answers' plus the level the feet are measured from: foot 7 over 4, trunk 7
   over 96, round 0 over 64. `one_ground` true, its own cutter as `ShadeWorld::lay`, its two pictures
   in place of `shade_mask`. The campaign's near parts moved 4 along their own way, the body's width and
   the looking-glass share handed in as `at`, `scale` and `times`. `most_verts` past what a full map
   needs, so none is left out.
3. The ripple: `WadeLaw::with` with the campaign's and the match's `Swell`s, `left.life_s` 0. Keep it as
   visible as the module has it when this row starts, and check that against the original.
4. All three stay under `cg_shadows` and the other settings the game already has; no new one.
   Rings left behind, or shades on each stair (`one_ground` false), are the modern look's to take, and
   then behind a setting (`variables`).

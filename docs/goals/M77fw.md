Status: open
Milestone: **Return to Castle Wolfenstein's thinning pieces, soft shades and ripples on the shared part**: its broken pieces, the shades under its figures and the ripple round a wader go through `engine/detail`, and its own code for the same is gone
Exit: the module keeps only its numbers, its names and its cutter; the classic look unchanged to the pixel; a piece half gone, a figure on stairs and a wader pictured on real maps beside before
Labs: `se-rtcw-level`

A session that writes only GPL-3.0-or-later code. The facts, in the map's unit, are in
`docs/clean-room/thinning-shades-ripples/answers.md`, its Round 2 before the rest. Hand `engine/detail` the
map's unit as it is: every length in a law is then in that unit, the defaults (metres) included.

1. Pieces: a `ThinLaw` a kind (body parts, the largest boss's too, hats, shards and spent cases 1 s; wood,
   rock, metal, brick, cloth and what falls from a ceiling 4 s; bone and rocket tubes 5 s; map glass 0)
   with the default powers; `make_thin_book` over the materials at load, a moving layer's first picture
   handed in. Round the shares to 0..255 at the draw. A material with no picture: the surface goes at the
   start of the thinning, but debris wearing a map's picture falls back on its model's. A material with
   no text at all wears the picture that has its name.
2. Shades: a `ShadeLaw` for the campaign and one for the match (their caps, halves and spans differ);
   the pale heights are the answers' plus the level the feet are measured from: foot 7 over 4, trunk 7
   over 96, round 0 over 64. `one_ground` true, its own cutter as `ShadeWorld::lay`, its two pictures
   in place of `shade_mask`. The campaign's near parts moved 4 along their own way, the body's width and
   the looking-glass share handed in as `at`, `scale` and `times`. `reach_m` 64 and `lift_m` 1. `most_verts`
   past what a full map needs, so none is left out (the game itself drops the rest of a body's shades and
   its ripple when its points run out). Shades are laid nearest first, not in the list's order: where two
   overlap the picture can move by one level of 255, so check the classic look there first.
3. The ripple: `WadeLaw::with`, `left.life_s` 0. Its material swells and brightens by itself, so keep that
   and leave both `Swell`s at mean 1 and swing 0; doing both swells it twice. "Unchanged" means a ripple
   that shows (Round 2).
4. Shades and ripples stay under `cg_shadows`; the thinning pieces are under no setting. In the original
   the ripples are there at 1, 2 and 3 and go only at 0: mend that here. No new setting. Rings left
   behind, or shades on each stair (`one_ground` false), are the modern look's to take, and then behind a
   setting that starts off (`variables`).

Status: done
Milestone: **Pieces that thin out instead of vanishing, and shades under what moves**: broken pieces fade by a material made from the picture they already wear; a soft shade is cut to the ground under each moving body, fainter the higher it is; a wader leaves rings on the water
Exit: it lives in `engine/detail` with its test and lab, off until a game asks for it; each game's use of it is a row of its own
Labs: `detail-moving`

**What there is.** `docs/detail.md` § Pieces that thin out, § Soft shades under moving bodies, § Rings
round a wader.
- `engine/detail/thinning.hpp`: how much of a piece is left, the two shares it is laid by, one plain skin
  a picture made at load.
- `engine/detail/shades.hpp`: the kinds of shade and a person's set of them, laid nearest first under a
  budget; on a level's triangles each stair is as dark as the body's height over it makes it.
- `engine/detail/wading.hpp`: rings left behind and a ring that stays with its body.

Written from the clean room's answers (`docs/clean-room/thinning-shades-ripples/`). Nothing is on by
itself: a game that never calls them draws as it did.

**Split off, since each needs a session of another licence.** Return to Castle Wolfenstein's move onto
this is M77fw (GPL-3.0-or-later). The older games' use of it is M77fx (GPL-2.0-or-later).

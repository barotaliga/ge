Status: done
Milestone: **Stencil shadows for every third-generation game**: `cg_shadows 2` casts a model's own shadow, away from the light where it stands, onto what lies behind it, in every game on the kit whose original has it
Exit: the material renderer (`kits/brush/app`) has the pass, off unless a game asks; Quake III Arena and Return to Castle Wolfenstein ask at `cg_shadows 2` and match their originals run with a stencil; each game says which of a body's parts cast; the ledgers' `cg_shadows` rows are closed
Labs: a picture lab with a figure beside a wall in both games; the frame's cost with sixteen figures

**Why (2026-12-22).** The setting is taken in both games and draws nothing above 1. Seen from the
original: Return to Castle Wolfenstein needs `r_stencilbits` 4 or more and then casts only what a
player holds, wears on the head and carries on the back, never the skeletal body; its
`cg_shadows 3` draws nothing at all. So the pass is worth most to Quake III Arena and to later games.

**Built (2026-12-23).** `kits/brush/app/cast_shadows.hpp` has the pass: a game asks at load
(`MeshRoom::casts`) and on a frame (`MaterialView::cast`), and a frame that does not ask encodes
nothing. There is no stencil: the sides are counted in a picture of their own against the view's
depth, so no pipeline or depth format of the other pictures changed. `gen3::MeshList::casts` says
which models cast. Quake III Arena asks at `cg_shadows 2`: figures, what they hold and wear, items
and pieces cast; shots, movers and what the eye itself holds do not. Its default stays 1, the blob.

**Held to the original.** Lab `gen3-shadows` stands a model where the original's console stands one
and lays the two shadows over each other. Return to Castle Wolfenstein's own program, run with 8
stencil bits on `xlabs`, nine models from 220 to 65000 pixels of shadow: 97.3 to 100% of the two
shadows are the same pixels. Its limit on a crowded batch is higher than Quake III Arena's
(`CastRules::batch` 1000 there): every model tried casts, up to the largest it ships, 1549
vertices, so its module asks with 4000.

**The cost.** Sixteen figures of 828 vertices, every one near and casting (7692 sides), 640 x 480 on the
software renderer in the debug build with its checks on: the CPU's part goes from 2.4 to 10.0 ms and the
whole frame from 15 to 57 ms. Sixteen plain things (76 vertices, 632 sides): 2.2 to 2.5 ms and 13 to
20 ms. Nothing is paid by a frame that does not ask. No GPU has timed it yet.

**Held to Quake III Arena's original (2026-12-23).** Its own program with 8 stencil bits and
`cg_shadows 2`, its world stopped, one frame with the shadows off and one with them. Ten models stood
with `testmodel` on `q3dm1`, `q3dm7` and `q3tourney2` (rocket launcher, BFG, red and yellow armour, quad,
a chest, two torsos, legs, a head; 534 to 14361 pixels of shadow): 99.8 to 100% of the two shadows are
the same pixels, and the frames are within 4 levels at 99.98% or more. A player in third person as the
game stages him (`se-q3-world --figure --fx="cg_shadows 2"`: Sarge on `q3dm1`, Visor on `q3tourney2`)
throws the same shadow with his body, head and gun, but for a pixel's edge where the idle clip is a few
milliseconds apart. Items cast there and here; from his own eyes a player's own body throws nothing in
either.

**Left.** A real graphics card has not timed it. Return to Castle Wolfenstein's module asks for the
pass: done in row M77ff.

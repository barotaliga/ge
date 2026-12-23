Status: open
Milestone: **Stencil shadows for every third-generation game**: `cg_shadows 2` casts a model's own shadow, away from the light where it stands, onto what lies behind it, in every game on the kit whose original has it
Exit: the material renderer (`kits/brush/app`) has the pass, off unless a game asks; Quake III Arena and Return to Castle Wolfenstein ask at `cg_shadows 2` and match their originals run with a stencil; each game says which of a body's parts cast; the ledgers' `cg_shadows` rows are closed
Labs: a picture lab with a figure beside a wall in both games; the frame's cost with sixteen figures

**Why (2026-12-22).** The setting is taken in both games and draws nothing above 1. Seen from the
original: Return to Castle Wolfenstein needs `r_stencilbits` 4 or more and then casts only what a
player holds, wears on the head and carries on the back, never the skeletal body; its
`cg_shadows 3` draws nothing at all. So the pass is worth most to Quake III Arena and to later games.

No session has built any of it. It is the kit's (GPL-2.0-or-later), so a session that has not read
GPL-3.0 source builds it.

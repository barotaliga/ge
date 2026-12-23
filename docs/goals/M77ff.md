Status: open
Milestone: **Return to Castle Wolfenstein asks for the kit's cast shadows and its light strength**: `cg_shadows 2` draws what the original draws with a stencil, and a storm's light is one light of the frame
Exit: at `cg_shadows 2` what a player holds, wears on the head and carries on the back casts through `kits/brush/app/cast_shadows.hpp`, the skeletal body and everything else as the original has it, `gen3-shadows` and a served level's frame matching the original run with `r_stencilbits 8`; `RtcwTrailLight::again` is gone for `MovingLight::times`, the charged loper's picture unchanged; the ledger's three `cg_shadows` rows are done
Labs: gen3-shadows; se-rtcw-level at a charged loper and at a figure, before and after

**Why (2026-12-23).** Rows M77el and M77em built both in the kit. The module's own files are
GPL-3.0-or-later, so a session of that licence moves them.

**How.** At load `MeshRoom::casts = true`; a frame that shows `cg_shadows 2` sets
`MaterialView::cast.on` and `cast.batch = 4000` (`ThingsDrawn::casts` and `cast_batch` carry them in the window): every
model the original was tried with casts, up to 1549 vertices. `gen3::MeshList::casts` is on while a
part that casts is added and off for the others. Decide what the setting means at the original's own
default of no stencil bits: there it draws nothing at 2. For the lights, set `times = 2` on the one
light in place of the second entry.

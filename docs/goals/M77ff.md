Status: done
Milestone: **Return to Castle Wolfenstein asks for the kit's cast shadows and its light strength**: `cg_shadows 2` draws what the original draws with a stencil, and a storm's light is one light of the frame
Exit: at `cg_shadows 2` what a player holds, wears on the head and carries on the back casts through `kits/bsp/app/cast_shadows.hpp`, the skeletal body and everything else as the original has it, `gen3-shadows` and a served level's frame matching the original run with `r_stencilbits 8`; `RtcwTrailLight::again` is gone for `MovingLight::times`, the charged loper's picture unchanged; the ledger's three `cg_shadows` rows are done
Labs: gen3-shadows; se-rtcw-level at a charged loper and at a figure, before and after

**Built (2026-12-23).** `games/rtcw/client/gpu_rtcw_things.cpp` asks for the kit's shadows in a frame at
`cg_shadows 2`, in the classic picture. What casts is what the original's scene lets cast: each thing
held or worn (head, hat, pack, gun, a loper's spinner, armour) as a body of its own, items, what lies or
stands about (a general's model, a locker, a mounted gun), pieces and debris. What does not: the body
under it all, whatever flies, moves, breaks or is a device, spirits, the viewer's own gun. A batch holds
4000 vertices, more than any model has, since the original's limit is higher than its models too.

**What the setting means.** 1 stays the default and is the soft one under everyone who stands. The
original at 2 draws nothing until it is run with `r_stencilbits 8`; we have no such setting, so 2 is
always the cast kind. 3 draws none, as there.

**Checked beside the original** (its world paused, one capture at 0 and one at 2, `r_stencilbits 8`):
the guard by `xlabs`' grating (eye 6 -486 56, pitch 20, yaw 46) and one in `escape1` (-270 752 -352, 20,
0) throw their helmet's and their gun's shadow, and nothing of the body. Ours on
`xlabs`, at the same eye, throws the same two onto the same wall (`escape1`'s guard does not stand
there in our run, so that one was not compared); the guard's pose is not the original's, as ours has seen
the player, so the shapes are not laid over each other here. Model for model that is `gen3-shadows`.

**A storm's light.** `RtcwTrailLight::times` is the light's `MovingLight::times`, so the charged loper's
light and the tesla's are one light of the frame each. The loper on `swf` (`se-rtcw-level --map=swf
--use=loper2 --charged=15 --spot="-448 -36 380 10.5 -79.4"`) is the picture it was, within four levels in
255 where the floor is lit.

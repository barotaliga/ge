Status: done
Milestone: **What a blow does to the view, shared**: shakes that fade with distance, the tip and roll away from a blow, blood on the lens, the dip of a landing, held to one strength setting
Exit: `engine/camera` takes blasts with a place, a reach and a length, and blows with a direction; older games get them as a modern choice, off in classic mode
Labs: `camera-shake`

The engine half is built: `engine/camera/jolt.hpp` (docs/camera.md § The jolt), one strength
(`v_jolt`), written from this row's words alone; no source of any game was read for it.

The games' half is built for every classic game (`games/shooters_edge/client/view/view_jolt.hpp`): on in
the modern look, held at 0 in classic mode (so at `r_quality 0`), the game's own hit kick and landing
dip left out while it is on. Its strength, `v_jolt 1`, was chosen by the owner off side-by-side films
(`se-stage --stand=1 --keep=`).

Return to Castle Wolfenstein's part (`games/rtcw/client/rtcw_eye`, `rtcw_demo_play`) tells its blows and its
landings, and leaves its own tip, dip and landing's tremble out. So are the shakes its explosions
carry, all but dynamite's, which is felt over most of a map. The blood on the eye, the red, the held
weapon's dip and every shake a script, a heavy monster or a mounted gun makes stay as they were.

**Blood on the lens** in the other games is not built: it is a picture over the view, not a motion of
it, and waits to be asked for.

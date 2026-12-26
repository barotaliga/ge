Status: in progress
Milestone: **What a blow does to the view, shared**: shakes that fade with distance, the tip and roll away from a blow, blood on the lens, the dip of a landing, held to one strength setting
Exit: `engine/camera` takes blasts with a place, a reach and a length, and blows with a direction; older games get them as a modern choice, off in classic mode
Labs: `camera-shake`

The engine half is built: `engine/camera/jolt.hpp` (docs/camera.md § The jolt), one strength
(`v_jolt`), written from this row's words alone; no source of any game was read for it.

Left:

- **The games' half**, in a session of the games' licence: each classic game steps the jolt on its own
  view, hands it the blasts, blows and landings it already knows of, on in the modern look and held at 0
  in classic mode (so at `r_quality 0`), its own hit kick left out while the jolt is on.
- **Blood on the lens** is not built: it is a picture over the view, not a motion of it, and waits to be
  asked for.

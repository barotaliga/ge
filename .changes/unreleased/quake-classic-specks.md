---
type: Fixed
title: Quake's blood, explosions and their light look as the original in vid_classic
---

In Quake's classic look every speck (blood off a hit, the blood trail of a thrown gib, an explosion's burst, a rocket's and a grenade's trail, a spike's or a gunshot's dust, a teleport's fog, lava) is stepped as the original stepped it: one palette entry at a time along its ramp, gone at once when its time ends, an opaque square under `vid_ref soft` and a small round dot under `vid_ref gl`, instead of a soft dot that faded in and out and drifted to grey. A blast's light reaches the walls as the original measured it (off the face's plane, then across it), so it falls off across a wall as it did. With `gl_flashblend 1` the glow disc shows, as large on the screen and about as bright as the original's. Under `vid_ref gl` the picture is drawn at the window's size whatever `r_scale` says, and Quake's palette is raised to the gamma GLQuake used (0.7) for its textures and specks, as the 3D-card renderer drew it. A match's blood spreads wider the more pellets hit, and the wizard's and the knight's spit hits take the original's colours.

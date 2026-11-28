---
type: Added
title: The camera's settings are cvars
---

Every camera setting a player turns is a cvar: `fov`, `v_eyeheight`, `v_bob`, `v_bob_cycle`, `v_bob_up`, `v_rollangle`, `v_rollspeed`, `v_kicktime`, `v_kickpitch`, `v_kickroll`, `v_idlescale`, `v_landdip`, `cam_chase_dist`, `cam_chase_up`, `fov_speed`, `cam_blend`, `v_motion` (comfort) and `v_shake`, plus `cl_camera` when a game asks for it. A game registers them with its own defaults and world unit (`add_camera_cvars`), and they are written over its camera ladder once a frame (`apply_camera_cvars`). Fall Line registers them, so a cfg or the console turns its camera, and `ge cvar ls cl_` lists them. `camera-rigs --motion=0` checks that no rig rolls the horizon at comfort 0.

---
type: Changed
title: Limp bodies fall on bones read from each model's own animation
---

With `v_ragdoll 1`, Quake's and Quake II's monsters and players now fall on bones worked out from their own animation frames instead of a generic body laid over them, so their skin tears less as they land: Quake's soldier's worst stretched edge goes from 4.2 to 3.4 times its length and the ogre's from 2.7 to 2.0. The bones are worked out once per model beside the map's load.

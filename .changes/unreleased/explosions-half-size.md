---
type: Changed
title: Explosions marched at half size on big renders
---

From a render 1600 pixels wide up, the explosions' march takes one ray per 2 x 2 block and is laid over the picture by depth, so walls keep their edges and the fire costs about a quarter as much at full resolution. Smaller renders are unchanged.

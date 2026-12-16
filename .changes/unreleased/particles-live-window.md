---
type: Changed
title: Particles draw only their live slots
---

The particle pool's draw covers only the live window of its ring: each slot's death is known when it is written, so the window's tail steps past the slots whose time has come, and a pool with a few live particles draws a few quads instead of all 16384. The picture is unchanged (the same slots in the same order).

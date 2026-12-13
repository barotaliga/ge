---
type: Fixed
title: Fading models blend smoothly at r_quality 0
---

In the classic look a see-through model (Quake II's explosions, the blaster's flash) is blended as the games blended it, in thirds under `vid_ref soft` and by its alpha under `vid_ref gl`, instead of the modern look's moving dither, which showed as interlacing.

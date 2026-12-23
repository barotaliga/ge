---
type: Changed
title: The living light's bounce keeps to the clock at high frame rates
---

Past 150 frames a second `ge::render::prepare_relight` runs a half round of the live bounce at most every 6.5 ms by the frame's clock (`FrameUniforms::time`), not in every frame, so its cost a second stops growing with the frame rate. A caller that hands no `seen` runs one a call, as before.

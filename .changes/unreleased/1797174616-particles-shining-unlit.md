---
type: Changed
title: Shining particles skip the light they never take
---

A shining particle (a classic palette speck, an ember) has no albedo, so the particles' fragment
shader no longer works out the sun's shadows, the sky, the sun's light and every lamp for it: the
same colour bit for bit, far less work per pixel for the classic games' particles.

---
type: Fixed
title: A rising step checks the ground's slope against 0.7 in double
---

The shooter's Quake III Arena collision set checks the ground under a body that is still rising against 0.7 in double, as the game's own step does, so ground whose rise is exactly the float 0.7 no longer counts as flat enough to step up from.

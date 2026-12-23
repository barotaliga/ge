---
type: Added
title: The living light, a world lit live by the lamps its walls can see
---

`ge::relight` works out which lamps each part of a world sees, and `render/relight.hpp` lights it by them at the pixel every frame: soft shadow edges, bounced light that follows a flickering lamp or a passing rocket, and figures that shade the floor and themselves from each lamp on its own. Games keep their baked lightmaps until they turn to it.

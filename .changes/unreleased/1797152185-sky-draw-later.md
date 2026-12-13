---
type: Changed
title: A map's load with the sky's faces left for later skips the sky pass's shader too
---

With `Sky::faces_later` set, `create_sky` also leaves the sky pass's shader and pipeline for
`create_sky_faces`, which makes them with the frame layout and pipeline set `create_sky` was
given; a look that never draws the sky pass no longer compiles its shader while a map loads.

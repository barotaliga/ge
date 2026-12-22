---
title: Light what is drawn beside a wall with face_light, not with the lightmap's number
date: 2026-12-22
scope: games/shooters_edge/client, kits/brush/app
concepts: face_light as_faces_lit gas_light_at painted_light light_at strikes strands casings white_luminance
---
The modern look multiplies a texture and its light in the DISPLAY's values and by
`Options::brightness` (1 / kDayWhite). A pass handed `2 x luxel` as "the light in whites" comes out
several times darker than the wall it lies on, and grey where the wall is warm. Hand it
`brush::app::face_light` (the CPU's `lit_face`; `as_faces_lit` and `gas_light_at` in
`world_draw.cpp`) with the thing's own colour. Check it in a picture: dust off a floor is about as
bright as the floor.

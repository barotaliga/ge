Status: in progress
Milestone: **A moving light that takes light away**: a pool of shadow round a thing, on the level's surfaces alone
Exit: a `MovingLight` that `darkens` leaves of each surface it reaches what one less its blob comes to, with the reach and colour of any other moving light, and changes no model's light
Labs: `q3-look` (`--lights="x y z radius r g b dark"`; `tests/brush_material_light_test.cpp`, `tests/brush_grid_light_test.cpp`)

**Built (2026-12-22).** `kits/brush/app/material_light.hpp`: `MovingLight::darkens` beside
`additive`, and `light_blend`, how each kind is laid on the frame. In fog it fades with the surface
toward no darkening. `entity_light` leaves such a light out. The classic picture draws it, as it does
every moving light on this path.

Next: the spirits' dark hall looked at in the game.

---
type: Added
title: What glows in a map can flicker and light the room with it
---

`ge::relight::Field::glows` lists the pieces of a map's glowing faces (lava, lit panels), about 4 m each, and `ge::render::set_relight_glows` gives each a level a frame, whose change goes round the room by the live bounce. Kept fields are version 7: older ones are worked out again.

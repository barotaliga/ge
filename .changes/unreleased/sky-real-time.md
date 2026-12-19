---
type: Added
title: Sun and moon shine through a map's sky openings in real time
---

Under `r_light_sources 2` (the modern look's), the sky's light through a classic map's sky openings is now worked out each frame over the map's baked light: the sun throws its light and shadows through the opening (a grate's bars stand out on the walls) and dims as clouds pass over it, and at night the moon keys instead, lifted as the night sky seen through the openings is. Rooms that see no sky are unchanged, and no lightmap rebake is needed.

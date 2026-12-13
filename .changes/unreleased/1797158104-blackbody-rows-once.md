---
type: Changed
title: The fire's blackbody table is worked out once a process
---

`blackbody_rows` makes the 64-row table once (on the bake thread when `start_bakes` ran) and
`blackbody_table` copies it, so the particles', explosions' and flames' creation no longer
integrate the spectra each (about 3.7 ms a call at -O2 on x86): the "effects" part of a map's load.

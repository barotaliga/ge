---
type: Changed
title: The .ged and .geds formats are a standard, with neutral signatures
---

`docs/ged/README.md` describes `.ged` and `.geds` recordings byte by byte, so that anyone can write a reader or a writer, with example files. A `.ged` now begins with `demofile`, a `.geds` with `demolist` and a match report with `MTCH`; recordings made before are not read, and servers and the hub they report to must be updated together. `next_block` passes over a track whose packing it does not know.

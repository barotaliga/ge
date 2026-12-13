---
type: Fixed
title: The browser build compiles again
---

The browser build (the hub's viewer and player) failed in the bindless texture table, which the browser's WebGPU does not have. The table is now compiled out there and reports itself off, as on any device without bindless textures.

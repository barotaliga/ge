---
type: Changed
title: The web build treats warnings as errors
---
The `web` preset now builds with `GE_WERROR` on, like every other preset: the engine, the
games and the web viewer and player compile with no warning under Emscripten, so a new one
fails the build instead of piling up.

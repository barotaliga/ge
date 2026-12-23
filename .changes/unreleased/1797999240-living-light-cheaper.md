---
type: Changed
title: The living light costs less for moving lamps, their bounce and figures
---

A tile keeps its view of a moving lamp (`ge::render::RelightSettings::stale`) until the lamp has gone far enough for the shadows to show it, so a blast that stands still is traced once, and most tiles send 26 rays instead of 81. The live bounce goes round in two frames. `relight::light_body` takes a `BodyMemory` and can then be called every frame, at a quarter of the cost on the move and next to nothing at rest. Each `prepare_relight` must be followed by its `encode_relight`. The still light is the same to the bit.

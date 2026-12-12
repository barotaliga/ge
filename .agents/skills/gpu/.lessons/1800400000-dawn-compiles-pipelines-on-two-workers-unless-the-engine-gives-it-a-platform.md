---
title: Dawn compiles pipelines on two workers and keeps no cache unless the engine hands it a platform
date: 2026-12-12
scope: engine/gpu/dawn_platform.cpp, engine/gpu/pipeline_cache.cpp, engine/gpu/device.cpp, cmake/Dawn.cmake
concepts: [pipeline-workers, async-pipelines, blob-cache, caching-interface, load-time, dawn-platform, no-rtti]
---

- Dawn's default platform runs async pipeline creation on a pool of two threads: on lavapipe a
  map's 68 pipelines waited ~2 s on two cores while two idled. The engine's platform
  (`gpu/dawn_platform.hpp`, chained as `DawnInstanceDescriptor::platform`) makes the pool as wide
  as the machine and answers `GetCachingInterface` with the disk store (`gpu/pipeline_cache.hpp`).
- The platform's header is not in the prebuilt archive: `cmake/Dawn.cmake` fetches
  `DawnPlatform.h` and its export header at the pinned commit by hash. The prebuilt Dawn has no
  RTTI, so a file that subclasses its classes compiles with `-fno-rtti` (else: an undefined
  typeinfo at link).
- Measure a load with the cache both ways: `GE_GPU_CACHE=off` is the cold load a player's first
  start sees, the default the warm one. Most of a pipeline's compile on lavapipe is the driver's
  (NIR, ~75%), not Tint's.
- Before speeding up a frame on lavapipe, read `se-timedemo`'s GPU by pass and try a smaller and a
  larger `--size`: a time that scales with pixels is llvmpipe's raster, not the engine's CPU.

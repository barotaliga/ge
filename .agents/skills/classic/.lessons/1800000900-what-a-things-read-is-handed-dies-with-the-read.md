---
title: What a game's things are handed at the world's read dies with the read; ask the frame for the map
date: 2026-12-03
scope: games/shooters_edge/client/world_things.hpp, games/shooters_edge/q3/client/q3_effect_meshes.cpp
concepts: [world-things, things-read, things-frame, brush-tracer, use-after-free, fixture-halls, no-brushes, stale-binary, configure-depends]
---

Quake III's effects cut a lightning bolt and a shotgun's pellets at the world, so the drawer kept
a `BrushTracer` over `ThingsRead::map`. Its tests passed; the first lab run on a stock map read
freed memory: the read's map belongs to the world's read, which is let go once the draw is built.

**The rule:** keep nothing that points into `ThingsRead` past the read except what joined the
scene (a material's row) and what was copied (a model). What asks the map on a frame asks
`ThingsFrame::map`, and builds its helper (a tracer) the first time a frame hands it that map.

**What hid it, and what else cost a round:**

- The fixture halls written as a 46 map hold no brushes, so a trace through them meets nothing,
  and a unit test on the fixture never exercises a wall. A test that needs a wall makes one:
  `write_brush_world` with two `box_brush`es, read back as a 46 map
  (`tests/shooters_edge_q3_stage.hpp`'s `solid_hall`).
- A test links the game's GPU client library only when its own source includes
  `<game>/client/world_fx.hpp` or `world_materials.hpp` (`tests/CMakeLists.txt` reads the test's
  text at configure time). An include through a shared test header is not seen, and adding the
  include later needs `cmake build/<preset>` again before the link finds the library.
- A build that stops at the first failed link leaves the targets after it stale: the `labs`
  binary still ran the old code and drew a staged scene with none of the new effects. After a
  failed build, build the target you are about to run by name before reading its pictures.
- A strip that faces the eye is square to the lines of sight to its two ends, so it is square to
  its own length too, but not to the world's axes: check a strip's ends by the middle of each
  pair of corners, never by one corner.

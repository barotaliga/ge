---
title: A campaign's frame scanned class names and its map start walked every cube; table the names, halve the cubes
date: 2026-12-01
scope: games/shooters_edge/q2/server, plugins/shooter/hull.cpp, games/shooters_edge/sim/qc_program.cpp
concepts: [campaign-frame, class-name, name-table, contents-cells, qc-mirror, se-q2-map-sweep, se-coop-sweep, perf-record]
---

- The single-player games' cost is profiled with the sweeps on the real packs, monsters awake:
  `labs se-q2-map-sweep --game=<folder> [--mod=xatrix|rogue]` (its "listen's frame by map" table
  times each map) and `labs se-coop-sweep --game=<pack> --maps=<its maps> --progs=pack` for a Quake
  pack. A pack's folder needs the base game beside it: a scratch folder of symlinks.
- Three Quake II lookups scanned a list of class names with string compares, and they are asked of
  every entity many times a frame (every monster against every trigger): two fifths of the frame.
  A table built once (`q2_names.hpp`) cut the frame about threefold with every digest held. A
  `constexpr` scan keeps its compile-time use through `std::is_constant_evaluated()`.
- `perf` shows a function's samples but not always its caller: a symbol named `(anonymous)::kind_of`
  with only a `string_view` parameter was a third lookup in another file, not the one first read.
- A grid walked cube by cube from the head of a tree is found exactly by halving ranges of cubes
  from the nodes the range's box crossed: a box inside another never crosses a plane the outer
  one does not, even in floating point, as each sum only grows with the box. Keep the cube-by-cube
  form as the reference and compare the grids whole in a test and on the real maps.
- Allocations inside a parallel bake show up as the counting allocator's `note_alloc`, a third of
  the samples: reuse one set of lists per band.

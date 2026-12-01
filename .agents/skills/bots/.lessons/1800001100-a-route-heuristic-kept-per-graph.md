---
title: A route's heuristic speed is kept per graph, and checked in debug builds
date: 2026-12-01
scope: plugins/shooterbots/nav.cpp
concepts: [nav-route, nav-fastest, heuristic, route-s, perf, se-load, cache]
---

- `nav_route` scanned every link of the graph (a root and a division each) to find the
  heuristic's fastest speed, on every call. A short route (a mate's run to an item, `route_s`)
  expands a few dozen nodes, so the scan was most of its cost: a quarter of the bots' thinking on
  dm3. `nav_fastest` keeps it in the graph while `links` stays at the same storage and size.
- A link's time or a node's place changed in place keeps the storage and the size: call
  `nav_links_changed(g)` after such a change (`nav_mark_beams`, se-trick's closed links). A debug
  build rescans on every route and aborts with that advice when the kept value is stale, so the
  tests and the smoke labs catch a missed call.
- Measure bot thinking with se-load's "bots a frame us" column, three runs of each build
  interleaved: one run's noise is about 5%. The match digest must not move.

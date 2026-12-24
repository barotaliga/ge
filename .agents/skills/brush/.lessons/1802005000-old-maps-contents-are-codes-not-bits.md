---
title: The tracer reads a version 29 map's contents as codes, not bits
date: 2026-12-24
scope: kits/brush/trace.hpp, kits/brush/cells.hpp
concepts: [contents, v29, water, bubbles, cells_as_brushes, remix]
---

On a version 29 map `BrushTracer::contents` answers the leaf's own code (-1 is open air), so testing a content bit on
it calls air water, and `trace` meets nothing, since the map stores no brushes. Code written for a map of brushes and
lent to such a map (a remix's effects) traces a copy made by `cells_as_brushes` instead, built while the map loads.

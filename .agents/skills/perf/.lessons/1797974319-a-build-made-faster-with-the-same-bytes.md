---
title: Making a long geometry build faster while its bytes stay the same
date: 2026-12-22
scope: kits/brush/compile/tree_split.cpp, kits/brush/compile/tree.cpp, kits/gen3/botmap_ways.cpp
concepts: [same-bytes, bot-map, build_tree, portals, own-threads, peak-memory, order-of-ids]
---

- Keep the old build's binary and its outputs' hashes from the first minute: each step is then
  checked on all the maps in a minute, and the first wrong one is the last one made.
- Leaving out work nobody reads still has to leave ids alone. Portals dropped between shut
  leaves changed the file because the piece behind a cut took over the id a dropped piece had freed;
  the later merges go through them in id order. Let the dropped one use up its id.
- Threads over a tree: build the parts apart, then number the nodes in one walk in the order a
  single thread would have met them. Lean nodes until then: the parts are all alive at once, and
  full ones cost 400 MB more on the largest map.
- One outlier's box can undo a grid: a few areas ran out to the space's edge and the bitset grid
  grew to 1.6 GB. Print the extents before trusting a cell size.
- Measure the old build alone as well. Three at a time on four cores read as twice the time.

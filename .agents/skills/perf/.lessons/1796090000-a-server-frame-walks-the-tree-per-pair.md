---
title: A server's frame can spend most of its time finding the same points' leaves again; remember them
date: 2026-11-30
scope: games/shooters_edge/server/bsp_map.cpp, games/shooters_edge/q1/net/qw_frame.cpp
concepts: [server-frame, vis, pvs, leaf-at, cluster, memo, se-load, perf-record]
---

- `perf record -g` on `labs se-load --basedir=<pack> --players=16 --servers=1` (release) names the
  server's dear parts beside the bots': `perf` is `/usr/lib/linux-tools/*/perf` after
  `apt-get install linux-tools-generic`; the bots' own cost (`nav_route`) is the bots thread's.
- The vis hook walked the map's tree for both points of every pair: each client against every
  entity, and nine points of a brush entity's box. The same points come again all frame, and a
  point's cluster never changes while the map is loaded, so a direct-mapped memo keyed by the
  point's exact bits is exact (digests held) and cut the 16-player frame from 1.29 to 0.31 ms.

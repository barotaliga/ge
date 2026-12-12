---
title: A load-path bake runs in slices and keeps its bytes when the min/max stretch reads the field after
date: 2026-12-12
scope: engine/render/clouds.cpp, engine/core/inflate.cpp, engine/prof/memory.cpp
concepts: [parallel-bands, cloud-noise, inflate, crc32, slicing-by-8, huffman-table, allocation-counters, load-time]
---

- A volume normalized by its own min and max splits cleanly: fill the doubles in z slices on
  `core::parallel_bands`, then take lo/hi and the bytes serially. Prove it by hashing the bytes of
  the old and the new build (the cloud's volumes: same FNV, 673 → 180 ms on 4 cores).
- `perf record` on a lab's load showed the lab's own counting allocator hot: three shared atomics
  bounced between threads. Sharded counters (one cache line each, summed on read) keep the counts.
- Inflate decoding one bit at a time and a byte-at-a-time CRC-32 were each ~150 ms of a Quake III
  map's load: a 9-bit first-level table and slicing-by-8 cut both; the lab's digest holds.

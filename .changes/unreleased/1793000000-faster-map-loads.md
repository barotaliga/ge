---
type: Changed
title: Maps load faster: pipelines compile on every core and are kept on disk
---

The GPU's pipelines now compile on every hardware thread instead of two, and what the compilers made of each one is kept in a cache folder on disk (`GE_GPU_CACHE` names another folder, `off` turns it off), so a map loaded again builds its pipelines from the cache. The load's own CPU work is faster too: the cloud's noise volumes are built on every core, pk3 files inflate through a lookup table and their checksums through slicing-by-8. Quake III Arena's first map loads in about 2.2 s instead of 3.6 s in the container, with every picture unchanged.

---
type: Changed
title: Picture labs run once in the smoke pass
---

`labs --repeat-picture=N` runs a picture lab N times instead of `--repeat`'s count. CTest's `labs_smoke` slices and `make labs-smoke` run sims, scenarios, drives and benches twice (the determinism check) and picture labs once, their digests still held against `tests/digests/`.

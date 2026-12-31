---
title: The QC mirror skips an entity by one memcmp of its bytes and the VM's touched mark
date: 2026-12-11
scope: games/shooters_edge/sim/qc_program.cpp, kits/quakec/vm.hpp, kits/quakec/vm.cpp
concepts: [qc-mirror, mirror-in, mirror-out, touched, full-mirror, perf, m98c]
---

A Quake pack's run was ~90% `mirror_in`/`mirror_out` (gdb sampling of the release labs). Threading
the QC handlers alone left a whole run unchanged; skipping copies is what pays. An entity is
passed over when its loop bytes (from `origin` to the end of `Edict`) equal those kept at its last
copy in, the record is not `Vm::touched`, and both sides were left equal after the last copy out.
Compare with one `memcmp`: comparing the 61 mirrored values one by one skipped 99% of the copies
yet ran SLOWER than copying (54 s vs 43 s). Anything that writes a record must mark it touched:
the non-const `entity_field`, STOREP, `clear_entity`, and a save's raw read of the records (fill
`touched` with 1). Read records in tests through the const `entity_field`, or the test marks every
record touched and cannot see a broken skip. The exactness test runs a `full_mirror` match beside
the kept one and was checked by breaking the skip on purpose.

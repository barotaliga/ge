---
title: MSVC indexes with both halves of a pair bound by structured binding
date: 2026-12-22
scope: kits/, tests/
concepts: [msvc, windows, structured-binding, optimiser, crash, array-pair, cdb]
---

`const auto [first, count] = runs[i];` over a `std::array<uint32_t, 2>`, then
`v[idx[k]]` for k from `first`: MSVC 14.52 at release loads the copied pair as one 64-bit word and
uses all of it as the index (`r14=000000060000003c` is first 0x3c, count 6), an access violation
in code that ASan and valgrind find clean on Linux. Read the two apart:
`const uint32_t first = runs[i][0], count = runs[i][1];`. It came back in `room_shape` two days
later: before writing `auto [first, count] = x[i]`, don't; a struct of two 32-bit numbers counts too.
Precheck's `narrowing` gate refuses it since 2026-12-24 (not a row of a plain C array: that is yours to see).

A crash only Windows has: a temporary one-job workflow on the draft pull request that builds the
one test program (about 9 minutes with the cache) and runs it under the runner's own `cdb.exe`
(`-G -c "sxe av; g; r; ub @rip; u @rip; k; q"`) names the instruction in one round. A test
program run whole exits 77 there when a GPU test in it skipped: that is a pass.

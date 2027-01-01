---
title: State of more than some tens of KB is remade where it stands, never by `= {}`
date: 2027-01-01
scope: engine, kits, games
concepts: [stack-overflow, bus-error, macos, pool-thread, parallel-bands, construct-at]
---

`*memory = {}` builds the whole value on the stack and then copies it (Clang does; GCC writes in place, so
Linux never shows it). A pool thread of `core::parallel_bands` has 512 KB of stack on macOS and 8 MB on
Linux: two such 330 KB values in one call chain ended a test in a bus error on the Mac alone. Write
`std::construct_at(memory.get())`. To find one here: `clang++ -O3 -fstack-usage -c file.cpp` lists each
function's stack, and `ulimit -s 512` before a Clang build of the program gives its threads the Mac's.

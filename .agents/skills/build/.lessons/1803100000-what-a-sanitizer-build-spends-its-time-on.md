---
title: A sanitizer build's cost is -O0 and relocations before it is the checks
date: 2026-12-21
scope: CMakeLists.txt, tools/precheck.sh
concepts: [asan, ubsan, debug-preset, relocations, no-pie, resident-set, ge-debugger]
---

`size -A <program>` on the `labs` program showed 1.1 GB of `.rela.dyn` and 1.3 GB of `.data`: UBSan's
per-check records, each with pointers the loader patches at every start of a position-independent
program. Linking with `-no-pie` took a gigabyte off the file and off each process, so more labs fit
side by side; `-O1 -g1` halved the run. `-O1` with sanitizers also raises false
`maybe-uninitialized` and `format-truncation` warnings, which only the release build now holds.

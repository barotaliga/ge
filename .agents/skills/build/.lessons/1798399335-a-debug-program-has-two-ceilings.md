---
title: A debug program has two ceilings, the sanitizer's shadow at 0x7fff7000 and 2 GB of addresses
date: 2026-12-27
scope: CMakeLists.txt, cmake/sanitizer_options.cpp
concepts: [asan, ubsan, shadow-memory, relocation, out-of-range, tm-clone-table, labs, fsanitize-trap, image-base]
---

"Shadow memory range interleaves" at start, or "relocation ... out of range ... .tm_clone_table" at link, says one
program's sections outgrew what a fixed-address program can span. `size -A build/debug/labs` names the section. In
2026-12 it was `.data`, 1.7 GB of the null and alignment checks' records; they are traps now and the labs hold 0.3 GB.
What is left there is the other checks' (bounds, overflow, vptr): the next to turn into a trap, before splitting the
program. A trapped fault prints "AddressSanitizer: ILL" with the stack; no message says null or misaligned, so read
the line it names. A flag check that needs the linker the tree uses must pass `-fuse-ld` itself:
`check_linker_flag` ignores `CMAKE_REQUIRED_LINK_OPTIONS` and asks GNU ld.

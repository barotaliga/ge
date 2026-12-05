---
title: A test links what its includes reach, read by directory at configure time
date: 2026-12-04
scope: cmake/TestLinks.cmake, tests/CMakeLists.txt
concepts: [test-links, link, narrow, include, configure, relink, opt-in]
---

Every test used to link every library, so one test in an empty tree waited for 2,345 build
steps and any library's change relinked all 1,185 tests. `cmake/TestLinks.cmake` gives a test
only the libraries with a source in a directory its includes reach (the test's own includes,
then each directory's headers' includes): a `core_` test is 18 steps, a `net_` test 232, a
Fall Line test 793, and no test links both games.

Directory by directory is the right grain: file by file costs a walk per test at every
configure, and directories are few (the whole pass adds under two seconds). It errs wide.

What it cannot see is a library reached through no header of its own: the counting allocator
came to every test through `ge_play`. Such a test names it (`// test-links: <target>`); a `ge:`
spelling is refused by the tag check.

Proving it took building and running every test, 40 at a time with the executables deleted
between batches: 120 of Shooter's Edge's ASan executables fill a 26 GB gap.

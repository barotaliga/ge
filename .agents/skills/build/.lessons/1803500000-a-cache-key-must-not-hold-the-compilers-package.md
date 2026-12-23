---
title: A compiler cache keyed on the compiler's bytes dies with its package
date: 2026-12-22
scope: cmake/CompilerCache.cmake, tools/ccache-share.sh
concepts: [ccache, compiler-check, compiler-update, cold-build, cache-miss, repackaged]
---

Every new container compiled cold, 0% hits, with nothing changed in the tree: the distribution had
repackaged the same GCC version, and `compiler_check=content` hashes the driver's bytes. Compare
`dpkg -l g++-13` with what filled the cache first; `diff -r` of the two packages' headers says whether
objects can be shared (one container header differed). The check names version and distribution now.
Prove a change to a key with an empty `CCACHE_DIR`, `GE_CCACHE_PULL_RUN=<a debug-objects run
dispatched on the branch>` and `ccache --show-stats`. A new key costs one cold run of each workflow.

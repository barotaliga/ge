---
title: A type of one name defined two ways is found by GCC's link-time optimizer, not by nm or the linker
date: 2026-12-12
scope: tools/odr-check.sh, CMakeLists.txt, CMakePresets.json, .github/workflows/odr.yml
concepts: [odr, wodr, lto, one-definition-rule, test-groups, gnu-ld, memory]
---

Two structs of one name in one namespace, in headers no file includes together, link without a
word and corrupt memory only in some builds (the merged `tests_classic` crashed in the coverage
build alone). `make odr-check` (the `odr` preset, `GE_ODR_CHECK`) compiles this tree's code at
`-O0 -flto` and links every `tests_<group>` with `-Werror=odr`, which names the type and both
definitions; the nightly `odr` workflow runs it and keeps the answer in one issue labelled `odr`.
`-O0` is enough: the clash is found while types are merged, before any code is made. GCC's
optimizer form needs GNU ld (mold and LLD do not read it) and `gcc-ar`; the preset sets both. The
Shooter's Edge test link holds about 8 GB, so links run one at a time (a two-at-once run was
killed for memory in the container, which the report lists apart from the clashes).

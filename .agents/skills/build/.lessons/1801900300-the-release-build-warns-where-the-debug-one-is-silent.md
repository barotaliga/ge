---
title: The merge queue's -O3 build refuses warnings that precheck's -O1 build with sanitizers never gives
date: 2026-12-22
scope: build/debug/compile_commands.json, .github/workflows/ci.yml, tests/render_material_maps_test.cpp
concepts: [stringop-overflow, release, optimised-build, merge-queue, vector-insert, false-positive]
---

GCC 13 at -O3 follows a small `std::vector` through inlining and calls a growing
`v.insert(v.end(), {r, g, b, a})` in a loop a write past the end (`-Wstringop-overflow`). It is a
false alarm, but `-Werror` ejects the pull request from the queue, and Clang's front end does not
see it either. Give the vector its size first and write by index. To look before the push, take
each changed file's line from `build/debug/compile_commands.json`, drop `-fsanitize=*`, `-g*`, the
`-O` flag and the two `-Wno-` flags debug adds (`format-truncation`, `maybe-uninitialized`), add
`-O3 -DNDEBUG` and send `-o` to `/dev/null`: twenty files took under two minutes. At -O2 the
warning does not show.

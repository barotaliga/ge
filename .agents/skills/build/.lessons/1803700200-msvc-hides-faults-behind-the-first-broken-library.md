---
title: One MSVC error in a low library hides every fault above it; run Windows on the pull request
date: 2026-12-23
scope: .github/workflows/ci.yml
concepts: [msvc, windows, full-ci, c4018, c4834, c4701, frexp, nodiscard]
---

The Windows job builds with `-k 0`, but an object waits for the libraries its target links, so a warning in
`engine/core` left 4500 of 6177 steps unbuilt for a day while three more faults landed behind it. When Windows is
red on main, label the fix `full-ci`: its Windows job shows what was hidden before the merge, not after.
What GCC and Clang let through: comparing an unsigned with a signed constant (C4018), dropping
`std::frexp`'s result (C4834: MSVC's `<cmath>` is `[[nodiscard]]`), a local filled through a pointer in a branch
(C4701: give it a value).
Number conversions (C4244) are `tools/msvc-narrowing.mjs`'s: when Windows names one it missed, add the shape
there, prove it on the file as it was before the mend, then run it over the whole tree: Windows compiles that
tree, so any other hit is a false alarm (`on ? 1 : 0` kept in a byte is one MSVC takes).
A Windows job "cancelled" at 150 minutes is a test that never ended (`ctest` alone has no limit): in its log, the
`Start` line with no result line names it. The rows pass `--timeout`, so the test is stopped and named instead.

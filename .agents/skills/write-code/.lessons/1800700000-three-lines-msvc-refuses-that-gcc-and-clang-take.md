---
title: Three lines MSVC refuses under the tree's warnings that GCC and Clang take: a whole number picked by a condition for a float, a plain 0 exchanged into a byte, a jump buffer set in a C++ function
date: 2026-12-03
scope: games/shooters_edge
concepts: [msvc, windows, c4244, c4611, narrowing, exchange, setjmp, main-red, full-ci]
---

Main's Windows row (MSVC, `/W4 /WX`) stopped at three lines no Linux gate saw, one merge after
another, because the matrix runs on main only and ninja stops at the first files that fail:

- `sound(s, n, name, everywhere ? 0 : 1)` into a `float` parameter: C4244 (an `int` expression
  that is not a constant, narrowed to `float`). Write the floats: `everywhere ? 0.0f : 1.0f`.
- `std::exchange(bytes[k], 0)` on a `uint8_t`: C4244 inside `<utility>` (the template assigns an
  `int`). Give the value its type: `std::exchange(bytes[k], uint8_t{0})`.
- `setjmp` in any C++ function: C4611, whatever the function holds. Where a C interface leaves by
  a long jump, hold that one warning off round that one function (`#pragma warning(push)`,
  `disable : 4611`, `pop`, under `_MSC_VER`) and say in its comment what a call may hold across it.

The container cannot run MSVC. A pull request that adds or changes many files in a game's code
and fears the row labels itself `full-ci`, which runs Windows on the pull request itself; a fix
found on main only shows the next error one merge later.

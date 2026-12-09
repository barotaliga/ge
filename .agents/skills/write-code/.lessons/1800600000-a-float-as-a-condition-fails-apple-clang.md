---
title: A float used as a condition passes GCC and fails Apple Clang; compare with zero, and run the local clang with the tree's warnings on new files
date: 2026-12-03
scope: games/shooters_edge/classic
concepts: [float-conversion, apple-clang, wconversion, macos, main-red, condition, compare-with-zero]
---

`if (!scale)` and `if (speed)` on a `float` compiled on Linux under the tree's warnings (GCC's
`-Wconversion` says nothing of a float turned into a yes or no) and stopped main's macOS row
three pull requests later: Apple Clang's `-Wconversion` holds `-Wfloat-conversion`, and the tree
builds with `-Werror`. The matrix runs on main only, so the pull request and the queue were green.
Write the comparison (`scale == 0`, `speed != 0`): the bits are the same. Before marking a pull
request ready that adds whole files, pass them through the container's clang with the same flags;
it reports what the macOS row will:

    clang++ -fsyntax-only -std=c++20 -Igenres -Ikits -Iengine -Igames -Itests -DGE_SOURCE_DIR=\"x\" \
      -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wno-sign-conversion -Werror <file.cpp>

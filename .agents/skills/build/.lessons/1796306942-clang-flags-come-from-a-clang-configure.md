---
title: Clang's warnings are checked with a Clang configure's flags, never a GCC database's
date: 2026-12-03
scope: tools/clang-syntax.mjs
concepts: [clang, fsyntax-only, compile-database, generator-expression, werror, macos]
---

The first cut of the Clang check took each file's command from the GCC build's
`compile_commands.json` and swapped the compiler. It reported 150 errors in one game's rules
that the macOS build on main compiles cleanly: that target is given a `-Wno-...` flag under
`$<CXX_COMPILER_ID:Clang,AppleClang>`, which a GCC configure never writes into the database. A
check that stands in for another compiler must read the flags that compiler's configure produces:
`cmake --preset clang` (about 35 s, nothing compiled) writes them, and the generated headers are
borrowed from the built GCC directory since they are text. Before trusting such a check, run it
over the whole tree and compare with the real build's result on main: every difference is a flag
the stand-in does not see.

---
title: Two patch releases of clang-format 18 format a macro whose body is a bare braced list differently
date: 2026-12-17
scope: games/shooters_edge/games/q3/net/q3_delta.cpp, tools/setup-macos.sh, Makefile
concepts: [clang-format, fmt-check, macro, braced-init, llvm-18, homebrew, mac]
---

CI's clang-format is Ubuntu's 18.1.3; a Mac's is Homebrew's llvm@18, 18.1.8, and no tap pins the
older patch release. The two disagree on a macro whose body is a bare `{ ... }` (18.1.3 keeps it
on a continuation line with spaces inside the braces, 18.1.8 joins it to the `#define` without),
so `make fmt-check` failed on every Mac. Name the type before the brace (`Q3Field { ... }`) and
both agree. To check a file against CI's release on a Mac: `python3.12 -m venv cf &&
cf/bin/pip install clang-format==18.1.3`, then diff `cf/bin/clang-format <file>` against the file.

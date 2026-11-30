---
title: A tool's test names the repository's files from GE_SOURCE_DIR, not the working folder
date: 2026-11-30
scope: tests/shooter_pmove_tool_test.cpp, tests/toolkit_pmove_test.cpp, plugins/shooter/pmove_tool.cpp
concepts: [toolkit, tool, test, ctest, working-folder, ge-source-dir, pmove]
---

A tool whose default file is a repository path (`ge pmove`'s recording,
`tests/golden/shooter_recording.txt`) finds it when run by hand from the root, and the test
passes when its binary is run from the root too. Under `make test`, ctest runs every test in the
build folder, so the same default misses and every case fails as "cannot read". Pass the file
explicitly from `GE_SOURCE_DIR` (every test is compiled with it) and keep the tool's default for
people and agents at the root. A test that checks a missing file's refusal must pass its own path
first, so the helper adds the source's path only when no such flag was given.

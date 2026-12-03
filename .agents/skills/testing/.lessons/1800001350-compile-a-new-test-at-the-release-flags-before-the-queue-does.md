---
title: Compile a new test at the release flags before the merge queue does
date: 2026-12-03
scope: tests/
concepts: [release-build, merge-queue, array-bounds, vector-insert, werror, precheck]
---

Precheck builds the debug preset. The merge queue's Linux row is the first place a new file meets
`-O3 -Werror`, where GCC 13's inliner reports things the debug build never does. A
`vector<string>::insert` of one of the vector's own elements (`v.insert(v.begin() + 5, v[5])`) is
refused there as `array subscript 0 is outside array bounds` in the string's destructor: a false
alarm from the reallocating path, but it ejects the pull request after a 15 minute wait.

Before a push that adds a test, compile it once the way the queue will: take its line from
`build/debug/compile_commands.json`, swap the debug flags for `-O3 -DNDEBUG -march=x86-64-v3` and
run it. Where the warning fires on an insert or erase in a test, build the vector in its final
order instead (reserve, then push back), which leaves the inliner no reallocation to reason about.

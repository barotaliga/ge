---
title: A glob over tests/ names the fenced files, so the fence lets them through
date: 2027-01-02
scope: tools/licence-fence.mjs, tests
concepts: [licence-fence, grep, glob, tests, gpl-3]
---

`grep word tests/*.cpp` prints the GPL-3.0 module's tests: the shell writes every file name out, and a
named file is not fenced. Search the folder (`grep -r word tests`) or a narrower glob (`tests/hub_*.cpp`).
Stray lines of our own code printed that way are recorded with `node tools/lift.mjs seen --source=ge`.

---
title: Write digests one lab at a time; two runs of --write-digests undo each other
date: 2026-12-23
scope: tests/digests, engine/lab
concepts: [digest, write-digests, parallel, baseline]
---

`labs <id> --write-digests=tests/digests` reads the whole folder and writes the whole folder back.
Four of them side by side all ended well, yet two of the four digests held the old value: the last
to finish wrote back what it had read before the others. Check labs in parallel, write them in turn
(or in one run), and read `git diff --stat tests/digests` after.

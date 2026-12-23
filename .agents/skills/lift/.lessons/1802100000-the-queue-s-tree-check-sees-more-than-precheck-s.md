---
title: The merge queue's `gpl-tree` can fail a new GPL helper that precheck's passed; run `make gpl-tree` whole when a GPL file gains a small general routine
date: 2026-12-23
scope: tools/similarity.mjs
concepts: [similarity, gpl-tree, precheck, merge-queue, helper, utf-8]
---

Precheck gives the tree check the changed files as `--ours`. A new helper in a GPL file that reads like
five of the engine's (a UTF-8 writer, the usual chain of ifs) was not held against them there, and the
queue threw the pull request out. `make gpl-tree` takes about a minute and shows it. The helper was
written again by its own rule (a count of the bytes that follow, one loop) and passed.

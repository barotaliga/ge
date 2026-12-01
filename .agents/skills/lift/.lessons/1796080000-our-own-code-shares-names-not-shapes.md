---
title: Across our own tree, names and comments match everywhere; only the blanked shape and constants tell a copy
date: 2026-11-30
scope: tools/similarity.mjs
concepts: [similarity, gpl-tree, false-positives, calibration, git-blame, licence]
---

The first run of `similarity.mjs tree` with the audit's verdict flagged 418 units and warned on
1101 of 20,006: 267 of the fails were `names` alone and 103 `comments` alone, because both sides
call one engine API and write one house style. Judged by the blanked token runs, translations and
constants only (`treeVerdict`), 31 failed, and each was a real duplicated routine. Similarity
cannot say which way code moved: `git blame` both units (the clone is shallow in a cloud session:
`git fetch --unshallow origin main` first) and settle a hit by which side came first; 19 of the
31 were MPL code older than its GPL twin, which is allowed.

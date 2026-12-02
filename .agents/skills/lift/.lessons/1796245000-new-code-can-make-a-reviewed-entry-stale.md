---
title: New code on one side can make a reviewed entry on the other side stale; run the whole tree audit before ready
date: 2026-12-02
scope: tools/similarity
concepts: [similarity, gpl-tree, stale, idiom, tree-reviewed, merge-queue]
---

A pull request that added a game's rules (GPL files only) was put out of the merge queue by
`make gpl-tree`: an MPL function listed in `tree-reviewed.json` was no longer flagged, and a
stale entry fails the audit. Nothing near that function had changed. A shape is an idiom once
enough functions hold it (eight), and the new files held the listed function's shape (a chain of
range tests) often enough to make it one, so the match it was listed for no longer counted.
Precheck runs the tree audit on the changed files only and cannot see this. Before marking a
pull request ready that adds many functions on either side of the licence line, run
`make gpl-tree` whole (about four minutes) and delete the entries it calls stale in the same
pull request.

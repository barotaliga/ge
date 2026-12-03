---
title: The GPL side is held against its sources too; a first run is listed as open by row, never waved through
date: 2026-12-02
scope: tools/similarity.mjs
concepts: [gpl-trace, rewrite, trace, open-entries, idioms, precheck, side]
---

The maintainer's rule: our GPL directories are GPL as a precaution, and a rewrite must still be
vastly different from what it was learnt from. `audit --side=gpl` (`make gpl-trace`) runs the same
verdicts over the GPL side. Three things made it land green without hiding anything: every hit of
the first run is an `open` entry carrying its roadmap row (`--write-open` writes them, the row is
set by directory), so the run prints all of them and fails only a new one; a run on a few files
(`--ours`, precheck) still reads the whole GPL side, because what counts as an idiom is counted
over every unit of ours and a file alone would score differently; and the session that built the
tool read none of the flagged code (the blind report gives scores and our names only), so the
triage is by score and directory and the rewrites are another session's. The audit sees only the
sources in the manifest: a community client read for a port must be listed to be compared.

A whole-tree gate races with main while its PR is open: two units of another thread's code landed
between the first run and the merge of main and failed the new audit. After every merge of
`origin/main`, run `make gpl-trace` again before pushing; a unit that arrived from main is listed
as open under a row (it is not this PR's rewrite) and its thread is told.

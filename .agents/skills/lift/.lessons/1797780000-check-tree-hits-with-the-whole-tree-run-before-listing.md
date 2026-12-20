---
title: A tree hit precheck shows may vanish in the whole-tree run; list it only after make gpl-tree
date: 2026-12-20
scope: .agents/skills/lift/tree-reviewed.json
concepts: [gpl-tree, tree-reviewed, stale, precheck, ci]
---

Precheck's narrow `gpl-tree` flagged four units of a new GPL-3.0 module (an enum file, two tests,
a declaration header) as struct matches against older files, and they were listed in
`tree-reviewed.json`. CI's whole-tree run, over the same tree after main was merged, flagged none
of them and failed on the four entries as STALE. Before listing a tree hit, run `make gpl-tree`
(the whole tree, about four minutes) and list only what it still flags.

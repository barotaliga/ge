---
title: Run the whole tree check before a push; precheck's narrow one misses what CI finds
date: 2026-12-23
scope: tools/similarity.mjs
concepts: [similarity, gpl-tree, file-scope, instantiation, stale]
---

Precheck passed and CI's `gpl-audit` failed twice over: a file's own lines (includes, usings,
explicit template instantiations inside the kit's namespace) matched a test of another licence by
chance, and a reviewed entry went stale once the code it named had moved. `node
tools/similarity.mjs tree` (45 s) shows both. Instantiations named from outside the namespace
(`template bool ge::gen3::tv_read(...)`) no longer match; a stale entry is deleted.

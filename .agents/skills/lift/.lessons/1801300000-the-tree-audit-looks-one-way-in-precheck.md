---
title: A GPL-3.0 file likened to a GPL-2.0 one shows only in the whole tree's audit
date: 2026-12-24
scope: tools/similarity.mjs, games/shooters_edge/rtcw/
concepts: [similarity, gpl-tree, precheck, table, data, coincidence]
---

- **Precheck's `gpl-tree` takes the changed files as "ours"**, and a GPL-3.0-or-later file is only ever the
  source side, so a new one likened to a lower tier's file passes here and fails in CI. After writing in a
  GPL-3.0-or-later module run `node tools/similarity.mjs tree` whole (about 3 minutes).
- **A run of like calls resembles any other run of like calls** (a table built by `push_back` against a
  test's `CHECK` lines). Write the table as `constexpr` rows with named fields and one loop: it is data
  then, and no longer looks like anything.

---
title: A fork added to the source manifest must not hide traces to its game; mark it forkOf and run both audits before and after
date: 2026-12-02
scope: tools/similarity.mjs
concepts: [gpl-sources, fork, idioms, candidates, gpl-trace, gpl-audit, manifest]
---

Adding ten community sources (forks of the three classic games) to `gpl-sources.json` made 19 of
83 known traces on the GPL side vanish, with no code of ours changed. Two causes, both in how many
near-copies of one routine the sources then held. A run counts as an idiom when eight differently
named functions hold it, and forks keep a game's routine under names of their own, so the
routine itself became an idiom: a source marked `forkOf` now counts only with runs no original
game holds. And the ten candidates a function is scored against were the ten sharing the most
runs, which near-copies of one big function filled: twelve more are now taken by the rarest runs
shared, two of one name at most.

What did not work: counting idioms per source (every small fork then has almost none, and vector
arithmetic flags by the dozen), and scoring a fixed number of candidates per source (three times
the run time). Every change to the manifest or the comparison is judged by the entries that go
STALE: a known trace that stops flagging when a source is ADDED is the tool's fault, not a
rewrite. Run both audits before and after, and read the stale list first.

More sources also mean more coincidences on the MPL side (39 reviewed units became 121): each is
read on our side only and listed with a reason about our code, or it is not listed.

The comparison is shared by three audits. The wider candidate search passed both source audits
and precheck, and then failed CI in `make gpl-tree`, which precheck ran only on changed files: a
change to `tools/similarity.mjs` runs all three audits whole (precheck does so now), and a rule
meant for one audit is a flag the others do not take (`compare`'s `wide`).

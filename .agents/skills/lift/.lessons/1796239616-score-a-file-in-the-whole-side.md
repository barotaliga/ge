---
title: Score a rewrite with the whole GPL side read, never a few files against the source
date: 2026-12-02
scope: tools/similarity
concepts: [similarity, gpl-trace, idiom, prototypes, false-fail]
---

`similarity.mjs compare --ours=<my thirty files>` failed a header of the rules' internal calls
(a long list of declarations matched 435 tokens of another list of declarations), and the same
header passed when the whole tier was given as `--ours`: what counts as an idiom is counted over
every unit of ours, so a list of prototypes is an idiom only when enough of our headers are read.
The trace audit (`similarity.mjs audit --side=gpl --ours=<files>`, `make gpl-trace`) reads the
whole side whatever it is asked to judge, so use that for the verdict on a GPL-side rewrite and
keep `compare` for a lift between two directories. A dispatch (one `switch` calling an entry
point a case) is the other shape that warns under `compare` alone and passes in the audit.

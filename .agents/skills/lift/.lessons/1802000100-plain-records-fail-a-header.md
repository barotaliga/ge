---
title: A header of plain records can FAIL `similarity.mjs compare` as a translation; `double at[3]{}` and a second header fix it
date: 2026-12-23
scope: engine/particles
concepts: [similarity, header, translation, records, file-scope, clean-room, comments]
---

`(file scope)` judges a header as one unit: a run of `double x[3] = {0, 0, 0};` fields is a skeleton of
braces, alike in any two headers of records. An auditor who finds it a false alarm still cannot list
it (a rewrite needs PASS or an explained WARN). What cleared it: each subject in a header of its own (the
knobs, the line, the marks) and zeros written `double at[3]{}`.

Comment phrases of five words count too, and the house style shares them. Word a head comment from
your own design, not from the answers: the reader's words are near the source's comments.

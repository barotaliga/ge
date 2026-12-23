---
title: A header's file scope fails the similarity gate against one module, and passes the audit
date: 2026-12-23
scope: tools/similarity.mjs, engine/render/glows.hpp
concepts: [similarity, compare, file-scope, translation, false-positive, header, declarations, audit]
---

`similarity.mjs compare` with one game module as `--source` called `glows.hpp:42 (file scope)` a
translation with no names in common, and after a rework of its declarations the same against another
source unit. Six older engine headers failed the same way: a small source holds too few functions for
the idiom rule to discount plain runs of struct members. Before rewriting a header for it, run `compare`
on two unrelated headers of the same directory as a control and `make gpl-audit` (it passed); then ask
the auditor to look at that one place. A function's own FAIL (here a textbook box test) was real: another
method, chosen before writing, cleared it.

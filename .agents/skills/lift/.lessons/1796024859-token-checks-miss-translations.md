---
title: A token check alone misses a routine translated into C++ idiom; the skeleton and the rename catch it
date: 2026-11-30
scope: tools/similarity.mjs
concepts: [similarity, translation, skeleton, rename, calibration, gpl-audit]
---

Calibrating the similarity gate on the GPL side, where code known to follow the classic sources
lives, the slide moves scored only 0.16 to 0.25 on `struct`: rewritten with C++ types, loops and
early returns, few runs of 10 tokens survive. What survived was the control flow, step for step
(`skeleton` 0.73 to 0.75 over 30 steps or more) and a near-perfect one-to-one rename (0.93) over
the runs that did match. The `translation` rule fails on those together. Second trap: counting a run's idiom
frequency per source function hid the routines a game keeps in several copies (two builds, client
and server) as idioms; count a source's functions once per name. Calibrate any new rule on both sides: the MPL tree must stay clean (idioms reviewed), and the known GPL-derived code must
still be caught, before and after, in the PR.

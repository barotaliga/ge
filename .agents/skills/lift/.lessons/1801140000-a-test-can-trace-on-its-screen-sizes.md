---
title: A test can be named as traced for its screen sizes; run gpl-trace before the full precheck
date: 2026-12-22
scope: tests/
concepts: [gpl-trace, similarity, numbers, test, rectangle, screen-size]
---

A rectangle test whose cases were all 640 x 480 with literal x, y, w, h was flagged on its numbers
alone (a warn fails the gate). Write such cases on a screen size of our own and state the results as
relations between the rectangles, not as literals. `make gpl-trace` takes about 40 s: run it with
fmt-check and agents-check before a full precheck, which only says so an hour later.

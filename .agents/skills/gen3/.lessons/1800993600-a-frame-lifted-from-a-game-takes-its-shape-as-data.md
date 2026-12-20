---
title: A delta frame lifted from one game takes its shape as data, not as code
date: 2026-12-19
scope: kits/gen3/delta.cpp
concepts: [delta, entity-frame, player-frame, lift, bit-stream, test]
---

The snapshot frames moved from Quake III Arena's module into the kit as `EntityFrame` and
`PlayerFrame`: the table, the number's word and bits, the body's form (a count, or the game's
change vectors) and the player's lists are data the game hands in, so the next game on the kit
fills a struct instead of copying the frame. Two catches. A frame over raw words must allow `to`
to be `from` (readers decode in place), so copy only when they differ and read each field before
writing it. And the bit stream codes whole bytes with prefix codes, so a test never asserts a
frame's width in bits: check that a write moved the cursor and that the read gives the record back.

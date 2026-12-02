---
title: A text format with no grammar is its reader: build the other reader as a harness and compare on damaged input
date: 2026-12-02
scope: genres/brush/material.cpp
concepts: [material, shader-script, parity, damaged-input, mutation, text-form, leftover-state, similarity]
---

A script format that grew with its game has no grammar to implement: what a file means is what
the game's reader does with it, and most of that shows only on input nobody meant to write (a
value missing at a line's end eats the next line's first word; a word is matched by its first
character in one place and whole in another; a comment opener means one thing to the cleaner and
another to the word reader). Reading the stock files alike proves little, since stock files are
the easy input. What found the rest:

1. **One text form for both readers.** `material_text` prints a material as fixed lines; a small
   harness around the game's own reader (`porting/parity/q3-materials/original.c`) prints the
   same lines from its records. Two readings are then a `diff`, and the first difference names
   the material and the field.
2. **Damaged copies, seeded.** `mutate.mjs` drops, doubles, swaps and replaces words and joins or
   breaks lines in one script a round; the round number is the seed, so a difference is run again
   alone. Compare every combination of the reader's options, not one.
3. **Tell the format from the reader's leftovers.** A difference may be state the original never
   clears (a slot keeping the previous material's value, bytes off the stack). That is not
   behaviour a script can rely on: pick the defined result in ours, clear the leftover in the
   harness with a comment saying why, and write it down in the working notes.

Keeping it ours while matching it: tables of small functions for what the source writes as one
long chain of comparisons, named value tables, one cursor type; then `tools/similarity.mjs
compare` against every file read. The tests hold the surprising cases by name, so a tidy-up that
"fixes" one fails.
